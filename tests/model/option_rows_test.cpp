#include <gtest/gtest.h>

#include "cmake/cmake_cache.h"
#include "model/option_rows.h"
#include "model/project.h"

using namespace agentic_cmake;
using namespace agentic_cmake::model;

namespace {

DeclaredOption declared(std::string name, bool editable) {
    return DeclaredOption{.name = std::move(name), .file = "CMakeLists.txt", .line = 1, .editable = editable};
}

cmake::CacheEntry entry(std::string name) {
    return cmake::CacheEntry{.name = std::move(name), .type = "BOOL", .value = "ON"};
}

}  // namespace

TEST(OptionRows, EntryOfAnEditableDeclaredOptionIsAnEditableOption) {
    const auto rows = option_rows({entry("ENABLE_TESTS")}, {declared("ENABLE_TESTS", true)});
    EXPECT_EQ(rows, (std::vector<OptionRow>{{.option = true, .editable = true}}));
}

TEST(OptionRows, EntryOfALockedDeclaredOptionIsAnOptionNotEditable) {
    const auto rows = option_rows({entry("LOCKED_OPT")}, {declared("LOCKED_OPT", false)});
    EXPECT_EQ(rows, (std::vector<OptionRow>{{.option = true, .editable = false}}));
}

TEST(OptionRows, OtherEntryIsNotAnOption) {
    const auto rows = option_rows({entry("CMAKE_BUILD_TYPE")}, {declared("ENABLE_TESTS", true)});
    EXPECT_EQ(rows, (std::vector<OptionRow>{{.option = false, .editable = false}}));
}

TEST(OptionRows, EachEntryGivesItsRowInTheOrderOfTheEntries) {
    const auto rows = option_rows({entry("ENABLE_TESTS"), entry("CMAKE_BUILD_TYPE"), entry("LOCKED_OPT")},
                                  {declared("ENABLE_TESTS", true), declared("LOCKED_OPT", false)});
    EXPECT_EQ(rows, (std::vector<OptionRow>{{.option = true, .editable = true},
                                            {.option = false, .editable = false},
                                            {.option = true, .editable = false}}));
}
