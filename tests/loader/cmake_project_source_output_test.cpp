#include <expected>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "temp_folder.h"
#include "cmake/cmake_cache.h"
#include "cmake/configure_command.h"
#include "cmake/configure_runner.h"
#include "loader/cmake_project_source.h"
#include "loader/presets_loader.h"
#include "loader/project_loader.h"

// The cmake output that a CMakeProjectSource keeps, and its static read when the configure fails (B11, B12, B13).
namespace {

namespace fs = std::filesystem;
using agentic_cmake::cmake::CacheEntry;
using agentic_cmake::cmake::ConfigureCommand;
using agentic_cmake::loader::CMakeProjectSource;
using agentic_cmake::loader::ConfigureRunner;
using agentic_cmake::loader::load_project;
using agentic_cmake::loader::PresetHost;
using agentic_cmake::loader::SourcedPreset;

// A fresh folder of its own holding `files` (relative path, text).
fs::path write_project(const std::string& name, const std::vector<std::pair<std::string, std::string>>& files) {
    const auto dir = agentic_cmake::tests::process_temp_folder() / "cmake_project_source_output_test" / name;
    fs::remove_all(dir);
    fs::create_directories(dir);
    for (const auto& [path, text] : files) {
        std::ofstream{dir / path, std::ios::binary} << text;
    }
    return dir;
}

// A fresh copy of the fixture project in a folder of its own.
fs::path copy_fixture(const std::string& name) {
    const auto dir = write_project(name, {});
    fs::remove_all(dir);
    fs::copy(fs::path(AGENTIC_CMAKE_TESTS_DIR) / "loader/data/fixture_project", dir, fs::copy_options::recursive);
    return dir;
}

// A runner that configures with the real cmake, then gives `output` as its whole output.
ConfigureRunner configuring_with_output(std::string output) {
    return [output = std::move(output)](const ConfigureCommand& command) -> std::expected<std::string, std::string> {
        const auto run = agentic_cmake::cmake::run_configure(command);
        if (!run) {
            return run;
        }
        return output;
    };
}

// A runner that fails with `output`, as cmake does on a project with an error.
ConfigureRunner failing_with(std::string output) {
    return [output = std::move(output)](const ConfigureCommand&) -> std::expected<std::string, std::string> {
        return std::unexpected(output);
    };
}

constexpr auto CoreProject = "cmake_minimum_required(VERSION 3.20)\n"
                             "project(demo NONE)\n"
                             "add_library(core INTERFACE)\n";
constexpr auto ConfigureError = "CMake Error at CMakeLists.txt:3 (add_library):\n  broken\n\n"
                                "-- Configuring incomplete, errors occurred!\n";

// The configure preset "dev", whose binaryDir is `${sourceDir}/out/dev`.
std::vector<SourcedPreset> dev_preset() {
    return {{.preset = {.name = "dev", .fields = {{"name", "dev"}, {"binaryDir", "${sourceDir}/out/${presetName}"}}},
             .file = "CMakePresets.json"}};
}

const PresetHost LinuxHost{.system_name = "Linux", .environment = {}};

// B11
TEST(CMakeProjectSource, PlainConfigureKeepsTheWholeOutput) {
    const auto source = copy_fixture("output_plain");

    const auto loaded = CMakeProjectSource{source, std::nullopt, {}, configuring_with_output("X")}.load();

    ASSERT_TRUE(loaded.has_value()) << loaded.error().message;
    EXPECT_EQ(loaded->output, "X");
    EXPECT_FALSE(loaded->configure_failed);
}

// B11
TEST(CMakeProjectSource, ConfigureWithChangesKeepsTheWholeOutput) {
    const auto source = copy_fixture("output_changes");
    ASSERT_TRUE(load_project(source, std::nullopt).has_value());
    const std::vector<CacheEntry> changes{{.name = "AGENTIC_TEST_FLAG", .type = "BOOL", .value = "ON"}};

    const auto loaded = CMakeProjectSource{source, source / "build", changes, configuring_with_output("X")}.load();

    ASSERT_TRUE(loaded.has_value()) << loaded.error().message;
    EXPECT_EQ(loaded->output, "X");
    EXPECT_FALSE(loaded->configure_failed);
}

// B11
TEST(CMakeProjectSource, PresetConfigureKeepsTheWholeOutput) {
    const auto source = copy_fixture("output_preset");
    const auto build = source / "out/dev";
    const auto run = [source, build](const ConfigureCommand&) {
        return configuring_with_output("X")(
            {.program = "cmake", .arguments = {"-S", source.string(), "-B", build.string()}});
    };
    const auto load = [source, run] { return load_project(source, dev_preset(), "dev", run, LinuxHost); };

    const auto loaded = CMakeProjectSource{source, load}.load();

    ASSERT_TRUE(loaded.has_value()) << loaded.error().message;
    EXPECT_EQ(loaded->output, "X");
    EXPECT_EQ(loaded->build_folder, std::optional<fs::path>{build});
    EXPECT_FALSE(loaded->configure_failed);
}

// B12
TEST(CMakeProjectSource, FailedConfigureFallsBackToTheEditableStaticRead) {
    const auto source = write_project("failed", {{"CMakeLists.txt", CoreProject}});

    const auto loaded = CMakeProjectSource{source, std::nullopt, {}, failing_with(ConfigureError)}.load();

    ASSERT_TRUE(loaded.has_value()) << loaded.error().message;
    EXPECT_TRUE(loaded->project.find_target("core").has_value());
    EXPECT_FALSE(loaded->read_only);
    EXPECT_EQ(loaded->build_folder, std::optional<fs::path>{source / "build"});
    EXPECT_TRUE(loaded->configure_failed);
    EXPECT_EQ(loaded->output, ConfigureError);
    ASSERT_TRUE(loaded->texts.contains("CMakeLists.txt"));
    EXPECT_EQ(loaded->texts.at("CMakeLists.txt"), CoreProject);
}

// B12
TEST(CMakeProjectSource, FailedPresetConfigureFallsBackWithTheBinaryDirOfThePreset) {
    const auto source = write_project("failed_preset", {{"CMakeLists.txt", CoreProject}});
    const auto load = [source] {
        return load_project(source, dev_preset(), "dev", failing_with(ConfigureError), LinuxHost);
    };

    const auto loaded = CMakeProjectSource{source, load}.load();

    ASSERT_TRUE(loaded.has_value()) << loaded.error().message;
    EXPECT_TRUE(loaded->project.find_target("core").has_value());
    EXPECT_FALSE(loaded->read_only);
    EXPECT_EQ(loaded->build_folder, std::optional<fs::path>{source / "out/dev"});
    EXPECT_TRUE(loaded->configure_failed);
    EXPECT_EQ(loaded->output, ConfigureError);
}

// B13
TEST(CMakeProjectSource, FailedConfigureWithoutCMakeListsGivesTheStaticErrorAndTheOutput) {
    const auto source = write_project("failed_empty", {});

    const auto loaded = CMakeProjectSource{source, std::nullopt, {}, failing_with(ConfigureError)}.load();

    ASSERT_FALSE(loaded.has_value());
    EXPECT_TRUE(loaded.error().message.contains("CMakeLists.txt")) << loaded.error().message;
    EXPECT_FALSE(loaded.error().message.contains("CMake Error")) << loaded.error().message;
    EXPECT_EQ(loaded.error().output, ConfigureError);
}

// B12 A1: the real cmake on a project with an error.
TEST(CMakeProjectSource, RealCMakeErrorFallsBackToTheStaticRead) {
    const auto text = std::string{CoreProject} + "target_link_libraries(missing INTERFACE core)\n";
    const auto source = write_project("real_error", {{"CMakeLists.txt", text}});

    const auto loaded = CMakeProjectSource{source, std::nullopt, {}}.load();

    ASSERT_TRUE(loaded.has_value()) << loaded.error().message;
    EXPECT_TRUE(loaded->project.find_target("core").has_value());
    EXPECT_FALSE(loaded->read_only);
    EXPECT_EQ(loaded->build_folder, std::optional<fs::path>{source / "build"});
    EXPECT_TRUE(loaded->configure_failed);
    EXPECT_TRUE(loaded->output.contains("CMake Error")) << loaded->output;
}

// B11 A2: the real cmake on a project without error.
TEST(CMakeProjectSource, RealCMakeKeepsTheOutputOfASuccessfulConfigure) {
    const auto source = write_project("real_success", {{"CMakeLists.txt", CoreProject}});

    const auto loaded = CMakeProjectSource{source, std::nullopt, {}}.load();

    ASSERT_TRUE(loaded.has_value()) << loaded.error().message;
    EXPECT_FALSE(loaded->configure_failed);
    EXPECT_TRUE(loaded->output.contains("-- Configuring done")) << loaded->output;
}

}  // namespace
