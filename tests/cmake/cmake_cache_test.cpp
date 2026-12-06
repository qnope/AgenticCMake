#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "temp_folder.h"
#include "cmake/cmake_cache.h"

namespace {

using agentic_cmake::cmake::CacheEntry;
using agentic_cmake::cmake::read_cmake_cache;

std::filesystem::path write_cache(std::string_view content) {
    const auto* info = ::testing::UnitTest::GetInstance()->current_test_info();
    const auto dir = agentic_cmake::tests::process_temp_folder() / "cache_test" / info->name();
    std::filesystem::create_directories(dir);
    const auto path = dir / "CMakeCache.txt";
    std::ofstream(path) << content;
    return path;
}

std::vector<CacheEntry> read_text(std::string_view content) {
    const auto entries = read_cmake_cache(write_cache(content));
    EXPECT_TRUE(entries.has_value());
    return entries.value_or(std::vector<CacheEntry>{});
}

const CacheEntry* find_entry(const std::vector<CacheEntry>& entries, std::string_view name) {
    const auto found = std::ranges::find(entries, name, &CacheEntry::name);
    return found == entries.end() ? nullptr : &*found;
}

TEST(CMakeCache, ReadsNameTypeValueAndHelp) {
    const auto entries = read_text("//Choose the type of build.\nCMAKE_BUILD_TYPE:STRING=Debug\n");
    ASSERT_EQ(entries.size(), 1u);
    EXPECT_EQ(entries[0].name, "CMAKE_BUILD_TYPE");
    EXPECT_EQ(entries[0].type, "STRING");
    EXPECT_EQ(entries[0].value, "Debug");
    EXPECT_EQ(entries[0].help, "Choose the type of build.");
    EXPECT_FALSE(entries[0].advanced);
}

TEST(CMakeCache, JoinsMultiLineHelp) {
    const auto entries = read_text("//First line.\n//Second line.\nX:STRING=1\n");
    ASSERT_EQ(entries.size(), 1u);
    EXPECT_EQ(entries[0].help, "First line.\nSecond line.");
}

TEST(CMakeCache, HelpBelongsOnlyToTheNextEntry) {
    const auto entries = read_text("//Help of X.\nX:STRING=1\nY:STRING=2\n");
    ASSERT_EQ(entries.size(), 2u);
    EXPECT_EQ(entries[1].help, "");
}

TEST(CMakeCache, ReadsEmptyValue) {
    const auto entries = read_text("X:STRING=\n");
    ASSERT_EQ(entries.size(), 1u);
    EXPECT_EQ(entries[0].value, "");
}

TEST(CMakeCache, KeepsEqualSignsInValue) {
    const auto entries = read_text("X:STRING=a=b\n");
    ASSERT_EQ(entries.size(), 1u);
    EXPECT_EQ(entries[0].value, "a=b");
}

TEST(CMakeCache, IgnoresHashCommentsAndBlankLines) {
    const auto entries = read_text("# This is a comment\n\n#####\nX:BOOL=ON\n\n");
    ASSERT_EQ(entries.size(), 1u);
    EXPECT_EQ(entries[0].name, "X");
    EXPECT_EQ(entries[0].help, "");
}

TEST(CMakeCache, MarksAdvancedEntries) {
    const auto entries = read_text("X:BOOL=ON\nZ:BOOL=OFF\nX-ADVANCED:INTERNAL=1\n");
    const auto* x = find_entry(entries, "X");
    const auto* z = find_entry(entries, "Z");
    ASSERT_NE(x, nullptr);
    ASSERT_NE(z, nullptr);
    EXPECT_TRUE(x->advanced);
    EXPECT_FALSE(z->advanced);
}

TEST(CMakeCache, OmitsInternalEntries) {
    const auto entries = read_text("X:BOOL=ON\nY:INTERNAL=1\nX-ADVANCED:INTERNAL=1\n");
    EXPECT_EQ(find_entry(entries, "Y"), nullptr);
    EXPECT_EQ(find_entry(entries, "X-ADVANCED"), nullptr);
    EXPECT_EQ(entries.size(), 1u);
}

TEST(CMakeCache, KeepsCMakeCommandAndHomeDirectoryAsInternal) {
    const auto entries = read_text(
        "CMAKE_COMMAND:INTERNAL=/usr/bin/cmake\nCMAKE_HOME_DIRECTORY:INTERNAL=/src\nY:INTERNAL=1\n");
    const auto* command = find_entry(entries, "CMAKE_COMMAND");
    const auto* home = find_entry(entries, "CMAKE_HOME_DIRECTORY");
    ASSERT_NE(command, nullptr);
    ASSERT_NE(home, nullptr);
    EXPECT_EQ(command->type, "INTERNAL");
    EXPECT_EQ(command->value, "/usr/bin/cmake");
    EXPECT_EQ(home->type, "INTERNAL");
    EXPECT_EQ(home->value, "/src");
    EXPECT_EQ(find_entry(entries, "Y"), nullptr);
    EXPECT_EQ(entries.size(), 2u);
}

TEST(CMakeCache, ReadsTheStringsProperty) {
    const auto entries = read_text("X:STRING=Debug\nX-STRINGS:INTERNAL=Debug;Release;MinSizeRel\n");
    const auto* x = find_entry(entries, "X");
    ASSERT_NE(x, nullptr);
    EXPECT_EQ(x->strings, (std::vector<std::string>{"Debug", "Release", "MinSizeRel"}));
    EXPECT_EQ(find_entry(entries, "X-STRINGS"), nullptr);
    EXPECT_EQ(entries.size(), 1u);
}

TEST(CMakeCache, EntryWithoutStringsHasNone) {
    const auto entries = read_text("X:STRING=Debug\nY:STRING=a;b\nX-STRINGS:INTERNAL=Debug;Release\n");
    const auto* y = find_entry(entries, "Y");
    ASSERT_NE(y, nullptr);
    EXPECT_TRUE(y->strings.empty());
}

TEST(CMakeCache, MissingFileGivesErrorNamingPath) {
    const auto path = agentic_cmake::tests::process_temp_folder() / "no_such_dir" / "CMakeCache.txt";
    const auto entries = read_cmake_cache(path);
    ASSERT_FALSE(entries.has_value());
    EXPECT_NE(entries.error().find(path.string()), std::string::npos);
}

} // namespace
