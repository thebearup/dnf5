// Copyright Contributors to the DNF5 project
// SPDX-License-Identifier: LGPL-2.1-or-later

#ifndef TEST_LIBDNF5_PLUGINS_REPO_SNAPSHOT_FILTER_HPP
#define TEST_LIBDNF5_PLUGINS_REPO_SNAPSHOT_FILTER_HPP

#include <cppunit/extensions/HelperMacros.h>


class RepoSnapshotFilterTest : public CppUnit::TestCase {
    CPPUNIT_TEST_SUITE(RepoSnapshotFilterTest);
    CPPUNIT_TEST(test_parse_snapshot_time_valid);
    CPPUNIT_TEST(test_parse_snapshot_time_invalid);
    CPPUNIT_TEST(test_parse_exclude_repos);
    CPPUNIT_TEST(test_should_exclude_before_after_cutoff);
    CPPUNIT_TEST(test_should_exclude_excluded_repo);
    CPPUNIT_TEST(test_should_exclude_installed);
    CPPUNIT_TEST(test_should_exclude_missing_file_time);
    CPPUNIT_TEST_SUITE_END();

public:
    void test_parse_snapshot_time_valid();
    void test_parse_snapshot_time_invalid();
    void test_parse_exclude_repos();
    void test_should_exclude_before_after_cutoff();
    void test_should_exclude_excluded_repo();
    void test_should_exclude_installed();
    void test_should_exclude_missing_file_time();
};


#endif  // TEST_LIBDNF5_PLUGINS_REPO_SNAPSHOT_FILTER_HPP
