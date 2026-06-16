// Copyright Contributors to the DNF5 project
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "repo_snapshot_filter.hpp"

#include <libdnf5/base/base.hpp>
#include <libdnf5/plugin/iplugin.hpp>
#include <libdnf5/repo/repo_query.hpp>
#include <libdnf5/rpm/package_query.hpp>
#include <libdnf5/rpm/package_sack.hpp>
#include <libdnf5/rpm/package_set.hpp>

#include <cstdlib>
#include <cstring>
#include <ctime>
#include <set>
#include <stdexcept>
#include <string>

using namespace libdnf5;

namespace {

constexpr const char * PLUGIN_NAME{"repo_snapshot"};
constexpr plugin::Version PLUGIN_VERSION{.major = 1, .minor = 0, .micro = 0};
constexpr PluginAPIVersion REQUIRED_PLUGIN_API_VERSION{.major = 2, .minor = 0};

constexpr const char * attrs[]{"author.name", "author.email", "description", nullptr};
constexpr const char * attrs_value[]{
    "Microsoft",
    "azlinux@microsoft.com",
    "Client-side repository snapshot: filters packages by publish time."};


class RepoSnapshotPlugin : public plugin::IPlugin {
public:
    RepoSnapshotPlugin(libdnf5::plugin::IPluginData & data, libdnf5::ConfigParser &)
        : IPlugin(data) {}
    ~RepoSnapshotPlugin() override = default;

    PluginAPIVersion get_api_version() const noexcept override { return REQUIRED_PLUGIN_API_VERSION; }
    const char * get_name() const noexcept override { return PLUGIN_NAME; }
    plugin::Version get_version() const noexcept override { return PLUGIN_VERSION; }
    const char * const * get_attributes() const noexcept override { return attrs; }

    const char * get_attribute(const char * attribute) const noexcept override {
        for (size_t i = 0; attrs[i]; ++i) {
            if (std::strcmp(attribute, attrs[i]) == 0) {
                return attrs_value[i];
            }
        }
        return nullptr;
    }

    void init() override;
    void repos_loaded() override;

private:
    time_t snapshot_time{0};
    std::set<std::string> exclude_repos;
};


void RepoSnapshotPlugin::init() {
    // Read snapshot_time from environment variable (set by the dnf5 CLI plugin
    // when --snapshot-time is passed on the command line).
    const char * env = std::getenv("DNF5_SNAPSHOT_TIME");
    std::string time_str = env ? env : "";

    if (time_str.empty()) {
        return;
    }

    // Parse the POSIX timestamp. Fail closed on invalid input: proceeding with
    // snapshotting disabled would silently operate on the current (unfiltered)
    // repository even though a cutoff was explicitly requested via the
    // environment (e.g. DNF5_SNAPSHOT_TIME set directly, bypassing the CLI).
    if (!repo_snapshot::parse_snapshot_time(time_str, snapshot_time)) {
        throw std::runtime_error(
            "repo_snapshot plugin: invalid DNF5_SNAPSHOT_TIME '" + time_str +
            "' (expected a positive POSIX timestamp); refusing to proceed unfiltered");
    }

    // Read excluded repos from environment variable (set by the dnf5 CLI plugin
    // when --snapshot-exclude-repos is passed on the command line).
    const char * exclude_env = std::getenv("DNF5_SNAPSHOT_EXCLUDE_REPOS");
    if (exclude_env) {
        exclude_repos = repo_snapshot::parse_exclude_repos(exclude_env);
    }

    auto & logger = *get_base().get_logger();
    logger.info("repo_snapshot plugin: snapshot_time={}", snapshot_time);
    if (!exclude_repos.empty()) {
        std::string repos_list;
        for (const auto & r : exclude_repos) {
            if (!repos_list.empty()) repos_list += ", ";
            repos_list += r;
        }
        logger.info("repo_snapshot plugin: excluding repos: {}", repos_list);
    }
}


void RepoSnapshotPlugin::repos_loaded() {
    if (snapshot_time <= 0) {
        return;
    }

    auto & base = get_base();
    auto & logger = *base.get_logger();

    // Build a PackageQuery over all available packages (including excluded ones
    // so we don't miss packages that other plugins may have excluded).
    rpm::PackageQuery all_packages(base, rpm::PackageQuery::ExcludeFlags::IGNORE_EXCLUDES);

    // Collect packages whose file time (publish time) exceeds the snapshot time.
    // Requires a patched libsolv that provides SOLVABLE_FILETIME (enforced by the spec).
    rpm::PackageSet to_exclude(base);

    for (const auto & pkg : all_packages) {
        // Use file_time (repo publish time) to decide inclusion in the snapshot,
        // falling back to build_time when the publish time is unavailable.
        auto file_time = static_cast<time_t>(pkg.get_file_time());
        auto build_time = static_cast<time_t>(pkg.get_build_time());
        if (repo_snapshot::should_exclude_package(
                file_time, build_time, snapshot_time, pkg.is_installed(), pkg.get_repo_id(), exclude_repos)) {
            to_exclude.add(pkg);
        }
    }

    if (to_exclude.empty()) {
        logger.info("repo_snapshot plugin: no packages excluded by snapshot filter");
        return;
    }

    // Use add_user_excludes to hide the filtered packages from dependency resolution.
    base.get_rpm_package_sack()->add_user_excludes(to_exclude);

    logger.info("repo_snapshot plugin: excluded {} packages published after snapshot time {}", to_exclude.size(), snapshot_time);
}


std::exception_ptr last_exception;

}  // namespace


PluginAPIVersion libdnf_plugin_get_api_version(void) {
    return REQUIRED_PLUGIN_API_VERSION;
}

const char * libdnf_plugin_get_name(void) {
    return PLUGIN_NAME;
}

plugin::Version libdnf_plugin_get_version(void) {
    return PLUGIN_VERSION;
}

plugin::IPlugin * libdnf_plugin_new_instance(
    [[maybe_unused]] LibraryVersion library_version,
    libdnf5::plugin::IPluginData & data,
    libdnf5::ConfigParser & parser) try {
    return new RepoSnapshotPlugin(data, parser);
} catch (...) {
    last_exception = std::current_exception();
    return nullptr;
}

void libdnf_plugin_delete_instance(plugin::IPlugin * plugin_object) {
    delete plugin_object;
}

std::exception_ptr * libdnf_plugin_get_last_exception(void) {
    return &last_exception;
}
