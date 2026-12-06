#include <algorithm>
#include <expected>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "temp_folder.h"
#include "cmake/cmake_cache.h"
#include "cmake/configure_command.h"
#include "cmake/configure_runner.h"
#include "loader/presets_loader.h"
#include "loader/project_loader.h"
#include "presets/presets_file.h"

namespace {

namespace fs = std::filesystem;
using agentic_cmake::cmake::CacheEntry;
using agentic_cmake::cmake::ConfigureCommand;
using agentic_cmake::loader::LoadedProject;
using agentic_cmake::loader::load_project;
using agentic_cmake::loader::PresetHost;
using agentic_cmake::loader::SourcedPreset;
using ConfigureResult = std::expected<std::string, std::string>;

// A fresh copy of a fixture project of tests/model/data in a temp folder.
fs::path copy_fixture(const std::string& fixture, const std::string& name) {
    const auto dir = agentic_cmake::tests::process_temp_folder() / "loader_test" / name;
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
    ASSERT_TRUE(loaded.has_value()) << loaded.error().message;
    EXPECT_TRUE(has_query(build));
    expect_fixture(*loaded);
}

TEST(ProjectLoader, NoBuildFolderReusesValidDefault) {
    const auto source = copy_fixture("fixture_project", "reuse");
    ASSERT_TRUE(load_project(source, std::nullopt).has_value());
    const auto entries_before = std::distance(fs::directory_iterator(source), fs::directory_iterator());
    const auto loaded = load_project(source, std::nullopt);
    ASSERT_TRUE(loaded.has_value()) << loaded.error().message;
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
    ASSERT_TRUE(loaded.has_value()) << loaded.error().message;
    EXPECT_EQ(seen.arguments, std::vector<std::string>{(source / "build").string()});
}

TEST(ProjectLoader, NoBuildFolderConfiguresSourceBuild) {
    const auto source = copy_fixture("fixture_project", "fresh");
    const auto loaded = load_project(source, std::nullopt);
    ASSERT_TRUE(loaded.has_value()) << loaded.error().message;
    EXPECT_TRUE(fs::is_regular_file(source / "build/CMakeCache.txt"));
    expect_fixture(*loaded);
}

TEST(ProjectLoader, SyntaxErrorReturnsCMakeOutput) {
    const auto source = copy_fixture("broken_project", "broken");
    const auto loaded = load_project(source, std::nullopt);
    ASSERT_FALSE(loaded.has_value());
    EXPECT_NE(loaded.error().message.find("CMakeLists.txt"), std::string::npos);
    EXPECT_NE(loaded.error().message.find("CMake Error"), std::string::npos);
    ASSERT_TRUE(loaded.error().configure.has_value());
    EXPECT_EQ(loaded.error().configure->build_folder, source / "build");
    EXPECT_EQ(loaded.error().configure->output, loaded.error().message);
}

TEST(ProjectLoader, MissingReplyAfterConfigureNamesIt) {
    const auto source = copy_fixture("fixture_project", "no_reply");
    const auto loaded = load_project(source, std::nullopt, [](const ConfigureCommand&) {
        return std::expected<std::string, std::string>("configured");
    });
    ASSERT_FALSE(loaded.has_value());
    EXPECT_NE(loaded.error().message.find("reply"), std::string::npos);
    EXPECT_FALSE(loaded.error().configure.has_value());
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
    ASSERT_TRUE(loaded.has_value()) << loaded.error().message;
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
    ASSERT_TRUE(loaded.has_value()) << loaded.error().message;
    EXPECT_EQ(file_text(cache), before + "DEMO_LEVEL:STRING=fail\n");
}

// A build folder that was cleaned (removed) is configured again from the source, with the changes.
TEST(ProjectLoader, GivenBuildFolderThatDoesNotExistIsConfiguredFromTheSource) {
    const auto source = copy_fixture("fixture_project", "cleaned");
    const auto build = source.parent_path() / "cleaned_build";
    fs::remove_all(build);
    const std::vector<CacheEntry> changes{{.name = "DEMO_LEVEL", .type = "STRING", .value = "2"}};
    ConfigureCommand seen;
    const auto loaded = load_project(source, build, changes, [&](const ConfigureCommand& command) {
        seen = command;
        return ConfigureResult(std::unexpected("CMake Error: fail"));
    });
    ASSERT_FALSE(loaded.has_value());
    EXPECT_EQ(seen.program, "cmake");
    EXPECT_EQ(seen.arguments,
              (std::vector<std::string>{"-DDEMO_LEVEL:STRING=2", "-S", source.string(), "-B", build.string()}));
    ASSERT_TRUE(loaded.error().configure.has_value());
    EXPECT_EQ(loaded.error().configure->build_folder, build);
}

// The configure presets of a CMakePresets.json: "dev" and "nobin", which has no binaryDir.
std::vector<SourcedPreset> configure_presets(const std::string& binary_dir) {
    return {{.preset = {.name = "dev", .fields = {{"name", "dev"}, {"binaryDir", binary_dir}}},
             .file = "CMakePresets.json"},
            {.preset = {.name = "nobin", .fields = {{"name", "nobin"}}}, .file = "CMakePresets.json"}};
}

// A host whose environment has only OUT_ROOT = `out_root`.
PresetHost host_with_out_root(const fs::path& out_root) {
    return {.system_name = "Linux", .environment = [out_root](std::string_view name) -> std::optional<std::string> {
                if (name == "OUT_ROOT") {
                    return out_root.generic_string();
                }
                return std::nullopt;
            }};
}

// A runner that configures `source` into `build` with the real cmake, whatever the command.
agentic_cmake::loader::ConfigureRunner configuring_into(const fs::path& source, const fs::path& build) {
    return [source, build](const ConfigureCommand&) {
        return agentic_cmake::cmake::run_configure({.program = "cmake", .arguments = {"-S", source.string(), "-B", build.string()}});
    };
}

// A runner that records the command it receives in `seen`, then fails.
agentic_cmake::loader::ConfigureRunner recording_into(std::optional<ConfigureCommand>& seen) {
    return [&seen](const ConfigureCommand& command) {
        seen = command;
        return ConfigureResult(std::unexpected("stop"));
    };
}

TEST(ProjectLoader, PresetRunnerReceivesThePresetCommandInTheSourceFolder) {
    const auto source = copy_fixture("fixture_project", "preset_command");
    std::optional<ConfigureCommand> seen;
    const auto loaded = load_project(source, configure_presets("${sourceDir}/out/${presetName}"), "dev",
                                     recording_into(seen));
    ASSERT_TRUE(seen.has_value());
    EXPECT_EQ(seen->program, "cmake");
    EXPECT_EQ(seen->arguments, (std::vector<std::string>{"--preset", "dev"}));
    EXPECT_EQ(seen->working_folder, source);
}

TEST(ProjectLoader, PresetProjectAndCacheAreReadFromTheResolvedBinaryDir) {
    const auto source = copy_fixture("fixture_project", "preset_binary_dir");
    const auto out_root = source.parent_path() / "preset_binary_dir_out";
    fs::remove_all(out_root);
    const auto build = out_root / "dev";
    const auto loaded = load_project(source, configure_presets("$env{OUT_ROOT}/${presetName}"), "dev",
                                     configuring_into(source, build), host_with_out_root(out_root));
    ASSERT_TRUE(loaded.has_value()) << loaded.error().message;
    EXPECT_EQ(fs::weakly_canonical(loaded->build_folder), fs::weakly_canonical(build));
    EXPECT_TRUE(has_query(build));
    expect_fixture(*loaded);
}

TEST(ProjectLoader, PresetCommandUsesTheCMakeOfTheBinaryDirCache) {
    const auto source = copy_fixture("fixture_project", "preset_cmake_command");
    const auto build = source / "out/dev";
    fs::create_directories(build);
    std::ofstream(build / "CMakeCache.txt") << "CMAKE_COMMAND:INTERNAL=/opt/cmake/bin/cmake\n";
    std::optional<ConfigureCommand> seen;
    const auto loaded = load_project(source, configure_presets("${sourceDir}/out/${presetName}"), "dev",
                                     recording_into(seen));
    ASSERT_TRUE(seen.has_value());
    EXPECT_EQ(seen->program, "/opt/cmake/bin/cmake");
}

TEST(ProjectLoader, PresetWithoutBinaryDirGivesTheErrorWithoutRunning) {
    const auto source = copy_fixture("fixture_project", "preset_no_binary_dir");
    bool ran = false;
    const auto loaded = load_project(source, configure_presets("${sourceDir}/out"), "nobin",
                                     [&](const ConfigureCommand&) {
                                         ran = true;
                                         return ConfigureResult("configured");
                                     });
    ASSERT_FALSE(loaded.has_value());
    EXPECT_EQ(loaded.error().message, "no binaryDir");
    EXPECT_FALSE(loaded.error().configure.has_value());
    EXPECT_FALSE(ran);
}

TEST(ProjectLoader, PresetFailingRunnerGivesItsOutputAsTheError) {
    const auto source = copy_fixture("fixture_project", "preset_failing");
    const auto loaded = load_project(source, configure_presets("${sourceDir}/out/${presetName}"), "dev",
                                     [](const ConfigureCommand&) {
                                         return ConfigureResult(std::unexpected("CMake Error: preset failed"));
                                     });
    ASSERT_FALSE(loaded.has_value());
    EXPECT_EQ(loaded.error().message, "CMake Error: preset failed");
    ASSERT_TRUE(loaded.error().configure.has_value());
    EXPECT_EQ(loaded.error().configure->build_folder, source / "out/dev");
    EXPECT_EQ(loaded.error().configure->output, "CMake Error: preset failed");
}

}  // namespace
