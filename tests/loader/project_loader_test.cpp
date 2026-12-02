#include <algorithm>
#include <expected>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "cmake/cmake_cache.h"
#include "cmake/configure_command.h"
#include "cmake/configure_runner.h"
#include "loader/project_loader.h"

namespace {

namespace fs = std::filesystem;
using agentic_cmake::cmake::CacheEntry;
using agentic_cmake::cmake::ConfigureCommand;
using agentic_cmake::loader::LoadedProject;
using agentic_cmake::loader::load_project;

// A fresh copy of a fixture project of tests/model/data in a temp folder.
fs::path copy_fixture(const std::string& fixture, const std::string& name) {
    const auto dir = fs::temp_directory_path() / "agentic_cmake_loader_test" / name;
    fs::remove_all(dir);
    fs::create_directories(dir.parent_path());
    fs::copy(fs::path(AGENTIC_CMAKE_TESTS_DIR) / "loader/data" / fixture, dir, fs::copy_options::recursive);
    return dir;
}

void expect_fixture(const LoadedProject& loaded) {
    const auto& project = loaded.project;
    ASSERT_TRUE(project.find_target("app").has_value());
    ASSERT_TRUE(project.find_target("greet").has_value());
    EXPECT_EQ(project.find_target("app")->dependencies, std::vector<std::string>{"greet"});
    EXPECT_EQ(project.directories().size(), 2U);
    EXPECT_NE(std::ranges::find(loaded.cache, std::string("CMAKE_HOME_DIRECTORY"), &CacheEntry::name),
              loaded.cache.end());
}

std::string file_text(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

// A runner that rewrites the cache as cmake does with -D, then gives `result`.
agentic_cmake::loader::ConfigureRunner rewriting_cache(const fs::path& cache,
                                                       std::expected<std::string, std::string> result) {
    return [cache, result](const ConfigureCommand&) {
        std::ofstream(cache, std::ios::app | std::ios::binary) << "DEMO_LEVEL:STRING=fail\n";
        return result;
    };
}

bool has_query(const fs::path& build) {
    return fs::is_regular_file(build / ".cmake/api/v1/query/client-agentic-cmake/query.json");
}

TEST(ProjectLoader, ValidBuildFolderGiven) {
    const auto source = copy_fixture("fixture_project", "given");
    const auto build = source.parent_path() / "given_build";
    fs::remove_all(build);
    ASSERT_TRUE(agentic_cmake::cmake::run_configure({.program = "cmake", .arguments = {"-S", source.string(), "-B", build.string()}}));
    const auto loaded = load_project(source, build);
    ASSERT_TRUE(loaded.has_value()) << loaded.error();
    EXPECT_TRUE(has_query(build));
    expect_fixture(*loaded);
}

TEST(ProjectLoader, NoBuildFolderReusesValidDefault) {
    const auto source = copy_fixture("fixture_project", "reuse");
    ASSERT_TRUE(load_project(source, std::nullopt).has_value());
    const auto entries_before = std::distance(fs::directory_iterator(source), fs::directory_iterator());
    const auto loaded = load_project(source, std::nullopt);
    ASSERT_TRUE(loaded.has_value()) << loaded.error();
    EXPECT_EQ(std::distance(fs::directory_iterator(source), fs::directory_iterator()), entries_before);
    EXPECT_EQ(loaded->build_folder, source / "build");
    EXPECT_TRUE(has_query(source / "build"));
    expect_fixture(*loaded);
}

TEST(ProjectLoader, NoBuildFolderReusesDefaultWithItsCMake) {
    const auto source = copy_fixture("fixture_project", "reuse_command");
    ASSERT_TRUE(load_project(source, std::nullopt).has_value());
    ConfigureCommand seen;
    const auto loaded = load_project(source, std::nullopt, [&](const ConfigureCommand& command) {
        seen = command;
        return agentic_cmake::cmake::run_configure(command);
    });
    ASSERT_TRUE(loaded.has_value()) << loaded.error();
    EXPECT_EQ(seen.arguments, std::vector<std::string>{(source / "build").string()});
}

TEST(ProjectLoader, NoBuildFolderConfiguresSourceBuild) {
    const auto source = copy_fixture("fixture_project", "fresh");
    const auto loaded = load_project(source, std::nullopt);
    ASSERT_TRUE(loaded.has_value()) << loaded.error();
    EXPECT_TRUE(fs::is_regular_file(source / "build/CMakeCache.txt"));
    expect_fixture(*loaded);
}

TEST(ProjectLoader, SyntaxErrorReturnsCMakeOutput) {
    const auto source = copy_fixture("broken_project", "broken");
    const auto loaded = load_project(source, std::nullopt);
    ASSERT_FALSE(loaded.has_value());
    EXPECT_NE(loaded.error().find("CMakeLists.txt"), std::string::npos);
    EXPECT_NE(loaded.error().find("CMake Error"), std::string::npos);
}

TEST(ProjectLoader, MissingReplyAfterConfigureNamesIt) {
    const auto source = copy_fixture("fixture_project", "no_reply");
    const auto loaded = load_project(source, std::nullopt, [](const ConfigureCommand&) {
        return std::expected<std::string, std::string>("configured");
    });
    ASSERT_FALSE(loaded.has_value());
    EXPECT_NE(loaded.error().find("reply"), std::string::npos);
}

TEST(ProjectLoader, ChangesReachTheConfigureCommand) {
    const auto source = copy_fixture("fixture_project", "changes");
    ASSERT_TRUE(load_project(source, std::nullopt).has_value());
    const auto build = source / "build";
    const std::vector<CacheEntry> changes{{.name = "AGENTIC_TEST_FLAG", .type = "BOOL", .value = "ON"},
                                          {.name = "AGENTIC_TEST_TEXT", .type = "STRING", .value = "a b"}};
    ConfigureCommand seen;
    const auto loaded = load_project(source, build, changes, [&](const ConfigureCommand& command) {
        seen = command;
        return agentic_cmake::cmake::run_configure(command);
    });
    ASSERT_TRUE(loaded.has_value()) << loaded.error();
    EXPECT_EQ(seen.arguments,
              (std::vector<std::string>{"-DAGENTIC_TEST_FLAG:BOOL=ON", "-DAGENTIC_TEST_TEXT:STRING=a b", build.string()}));
    const auto flag = std::ranges::find(loaded->cache, std::string("AGENTIC_TEST_FLAG"), &CacheEntry::name);
    ASSERT_NE(flag, loaded->cache.end());
    EXPECT_EQ(flag->value, "ON");
    expect_fixture(*loaded);
}

TEST(ProjectLoader, FailedConfigureWithChangesRestoresTheCache) {
    const auto source = copy_fixture("fixture_project", "restore");
    ASSERT_TRUE(load_project(source, std::nullopt).has_value());
    const auto cache = source / "build/CMakeCache.txt";
    const auto before = file_text(cache);
    const std::vector<CacheEntry> changes{{.name = "DEMO_LEVEL", .type = "STRING", .value = "fail"}};
    const auto loaded = load_project(source, source / "build", changes,
                                     rewriting_cache(cache, std::unexpected("CMake Error: fail")));
    ASSERT_FALSE(loaded.has_value());
    EXPECT_EQ(file_text(cache), before);
}

TEST(ProjectLoader, SuccessfulConfigureWithChangesKeepsTheNewCache) {
    const auto source = copy_fixture("fixture_project", "keep");
    ASSERT_TRUE(load_project(source, std::nullopt).has_value());
    const auto cache = source / "build/CMakeCache.txt";
    const auto before = file_text(cache);
    const std::vector<CacheEntry> changes{{.name = "DEMO_LEVEL", .type = "STRING", .value = "fail"}};
    const auto loaded = load_project(source, source / "build", changes, rewriting_cache(cache, "configured"));
    ASSERT_TRUE(loaded.has_value()) << loaded.error();
    EXPECT_EQ(file_text(cache), before + "DEMO_LEVEL:STRING=fail\n");
}

}  // namespace
