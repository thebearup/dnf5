// Copyright Contributors to the DNF5 project
// SPDX-License-Identifier: LGPL-2.1-or-later

// Pure, side-effect-free helpers implementing the repo_snapshot filtering
// policy. They are kept in a header (separate from the plugin glue code) so
// they can be unit tested without loading the plugin or a real Base.

#ifndef LIBDNF5_PLUGINS_REPO_SNAPSHOT_FILTER_HPP
#define LIBDNF5_PLUGINS_REPO_SNAPSHOT_FILTER_HPP

#include <cerrno>
#include <cstdlib>
#include <ctime>
#include <set>
#include <string>

namespace repo_snapshot {

/// Parse a POSIX timestamp string into a positive time_t.
/// @param value  The string to parse (e.g. the value of --snapshot-time).
/// @param out    Set to the parsed time on success; left unchanged on failure.
/// @return true on success. false for empty input, non-numeric input,
///         trailing garbage after the number, or a non-positive value.
inline bool parse_snapshot_time(const std::string & value, time_t & out) {
    if (value.empty()) {
        return false;
    }

    errno = 0;
    char * end = nullptr;
    const long long parsed = std::strtoll(value.c_str(), &end, 10);
    if (errno != 0 || end == value.c_str() || *end != '\0' || parsed <= 0) {
        return false;
    }

    out = static_cast<time_t>(parsed);
    return true;
}

/// Parse a comma-separated list of repo IDs into a set. Surrounding whitespace
/// on each token is trimmed and empty tokens are dropped.
inline std::set<std::string> parse_exclude_repos(const std::string & value) {
    std::set<std::string> result;

    std::string::size_type start = 0;
    while (start < value.size()) {
        auto pos = value.find(',', start);
        if (pos == std::string::npos) {
            pos = value.size();
        }

        auto token = value.substr(start, pos - start);
        auto first = token.find_first_not_of(" \t");
        if (first != std::string::npos) {
            auto last = token.find_last_not_of(" \t");
            result.insert(token.substr(first, last - first + 1));
        }

        start = pos + 1;
    }

    return result;
}

/// Decide whether a package should be excluded from the snapshot.
///
/// A package is kept (not excluded) when:
///  - it is installed (installed packages are always kept), or
///  - its repo is in the exclusion list.
///
/// Otherwise the decision is based on the package's publish (file) time. When
/// the file time is unavailable (0) -- e.g. repositories or cached metadata
/// produced without SOLVABLE_FILETIME -- it falls back to the package build
/// time so that such metadata cannot silently expose packages newer than the
/// snapshot. If neither timestamp is available, the package is excluded: we
/// cannot prove it existed at the snapshot time, so keeping it could leak a
/// package newer than the cutoff.
inline bool should_exclude_package(
    time_t file_time,
    time_t build_time,
    time_t snapshot_time,
    bool is_installed,
    const std::string & repo_id,
    const std::set<std::string> & exclude_repos) {
    if (is_installed) {
        return false;
    }

    if (exclude_repos.count(repo_id) != 0) {
        return false;
    }

    // Prefer the repo publish (file) time; fall back to the build time when
    // it is unavailable.
    const time_t effective_time = file_time > 0 ? file_time : build_time;

    // Neither timestamp available -> cannot prove the package predates the
    // snapshot, so exclude it to avoid exposing a newer package.
    if (effective_time <= 0) {
        return true;
    }

    return effective_time > snapshot_time;
}

}  // namespace repo_snapshot

#endif  // LIBDNF5_PLUGINS_REPO_SNAPSHOT_FILTER_HPP
