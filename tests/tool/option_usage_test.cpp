#include <gtest/gtest.h>

#include "option_test_project.h"
#include "tool/option_usage.h"

using namespace agentic_cmake;
using namespace agentic_cmake::tool;
using namespace option_test;

using Lines = std::vector<std::string>;

TEST(OptionUsage, TheDeleteReportListsTheConditionsAfterTheDeleteAndTheRemovedValues) {
    EXPECT_EQ(delete_usage_report(sample_pending(), "ENABLE_SAN", {}),
              (Lines{"app: no condition; NOT MSVC; NOT MSVC (removes -O2, -Wextra)", "tests: no condition",
                     "docs: WIN32"}));
}

TEST(OptionUsage, TheRenameReportListsTheConditionsAfterTheRename) {
    EXPECT_EQ(rename_usage_report(sample_pending(), "ENABLE_SAN", "USE_SAN", {}),
              (Lines{"app: USE_SAN; USE_SAN AND NOT MSVC; NOT MSVC AND USE_SAN", "tests: USE_SAN",
                     "docs: NOT USE_SAN AND WIN32"}));
}

TEST(OptionUsage, TheReportListsEveryLockedUseAsNotChanged) {
    const std::vector<LockedUse> uses{{.file = "CMakeLists.txt", .line = 12}, {.file = "app/CMakeLists.txt", .line = 3}};
    EXPECT_EQ(rename_usage_report(sample_pending(), "LOCKED", "OTHER", uses),
              (Lines{"CMakeLists.txt:12: not changed", "app/CMakeLists.txt:3: not changed"}));
}

TEST(OptionUsage, TheReportOfAnUnusedOptionIsEmpty) {
    EXPECT_TRUE(delete_usage_report(sample_pending(), "LOCKED", {}).empty());
    EXPECT_TRUE(rename_usage_report(sample_pending(), "LOCKED", "OTHER", {}).empty());
}

// Acceptance A1.
TEST(OptionUsage, TheSanitizerReportListsAppWithNotMsvcAndTheLockedUse) {
    auto pending = sample_pending();
    auto app = target_of(pending, "app");
    app.chains = {{san_and_not_msvc()}};
    app.declared.links.clear();
    app.declared.compile_options = {value_in("-fsanitize=address", branch(0, 0))};
    pending.project = pending.project.with_targets({{.source_path = "."}}, {app});
    EXPECT_EQ(delete_usage_report(pending, "ENABLE_SAN", {{.file = "CMakeLists.txt", .line = 12}}),
              (Lines{"app: NOT MSVC", "CMakeLists.txt:12: not changed"}));
}
