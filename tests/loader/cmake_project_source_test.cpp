#include <expected>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <ranges>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "cmake/cmake_cache.h"
#include "cmake/configure_command.h"
#include "cmake/configure_runner.h"
#include "loader/cmake_project_source.h"
#include "loader/project_loader.h"

namespace {

namespace fs = std::filesystem;
using agentic_cmake::cmake::CacheEntry;
using agentic_cmake::cmake::ConfigureCommand;
using agentic_cmake::loader::CMakeProjectSource;

// A fresh copy of the fixture project in a temp folder of its own.
fs::path copy_fixture(const std::string& name) {
    const auto dir = fs::temp_directory_path() / "agentic_cmake_cmake_project_source_test" / name;
    fs::remove_all(dir);
    fs::create_directories(dir.parent_path());
    fs::copy(fs::path(AGENTIC_CMAKE_TESTS_DIR) / "loader/data/fixture_project", dir, fs::copy_options::recursive);
    return dir;
}

std::string file_text(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

std::vector<std::string> target_names(const agentic_cmake::model::Project& project) {
    return project.targets() | std::views::transform(&agentic_cmake::model::Target::name) |
           std::ranges::to<std::vector>();
}

std::vector<std::string> entry_names(const std::vector<CacheEntry>& entries) {
    return entries | std::views::transform(&CacheEntry::name) | std::ranges::to<std::vector>();
}

TEST(CMakeProjectSource, GivesTheProjectAndCacheOfLoadProjectWithItsBuildFolderAndTexts) {
    const auto source = copy_fixture("same");
    ASSERT_TRUE(agentic_cmake::loader::load_project(source, std::nullopt).has_value());
    const auto build = source / "build";
    const std::vector<CacheEntry> changes{{.name = "AGENTIC_TEST_FLAG", .type = "BOOL", .value = "ON"}};
    int runs = 0;
    const auto counting = [&](const ConfigureCommand& command) {
        ++runs;
        return agentic_cmake::cmake::run_configure(command);
    };
    const auto loaded = CMakeProjectSource{source, build, changes, counting}.load();
    ASSERT_TRUE(loaded.has_value()) << loaded.error();
    EXPECT_GE(runs, 1);
    const auto expected = agentic_cmake::loader::load_project(source, build, changes);
    ASSERT_TRUE(expected.has_value()) << expected.error();
    EXPECT_EQ(target_names(loaded->project), target_names(expected->project));
    EXPECT_EQ(loaded->project.find_target("app")->dependencies, std::vector<std::string>{"greet"});
    EXPECT_EQ(loaded->project.directories().size(), expected->project.directories().size());
    EXPECT_EQ(entry_names(loaded->variables), entry_names(expected->cache));
    EXPECT_EQ(loaded->build_folder, std::optional<fs::path>{build});
    EXPECT_FALSE(loaded->read_only);
    EXPECT_TRUE(loaded->missing_files.empty());
    ASSERT_TRUE(loaded->texts.contains("CMakeLists.txt"));
    EXPECT_EQ(loaded->texts.at("CMakeLists.txt"), file_text(source / "CMakeLists.txt"));
    ASSERT_TRUE(loaded->texts.contains("lib/CMakeLists.txt"));
    EXPECT_EQ(loaded->texts.at("lib/CMakeLists.txt"), file_text(source / "lib/CMakeLists.txt"));
}

TEST(CMakeProjectSource, FailedConfigureGivesItsError) {
    const auto source = copy_fixture("failed");
    const auto failing = [](const ConfigureCommand&) -> std::expected<std::string, std::string> {
        return std::unexpected("CMake Error: broken");
    };
    const auto loaded = CMakeProjectSource{source, std::nullopt, {}, failing}.load();
    ASSERT_FALSE(loaded.has_value());
    EXPECT_TRUE(loaded.error().contains("CMake Error: broken")) << loaded.error();
}

}  // namespace
