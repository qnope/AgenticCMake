#include <expected>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include <gtest/gtest.h>

#include <QCoreApplication>
#include <QElapsedTimer>

#include "temp_folder.h"
#include "cmake/configure_command.h"
#include "cmake/configure_runner.h"
#include "gui/main_window.h"
#include "gui/preset_command_runner.h"
#include "gui/presets_panel.h"
#include "gui/presets_use.h"
#include "loader/file_fetcher.h"
#include "loader/presets_loader.h"

using namespace agentic_cmake;
using namespace agentic_cmake::gui;
using presets::PresetKind;

namespace {

PresetsState normal_project() {
    return {.source = "/src/engine", .cmake_command = std::filesystem::path{"/opt/cmake/bin/cmake"}};
}

ProjectLoad succeeded_load(tool::LoadKind kind, std::optional<std::string> preset = std::nullopt) {
    return {.kind = kind, .preset = std::move(preset), .succeeded = true, .source = "/src/engine",
            .read_only = false, .cmake_command = std::filesystem::path{"/opt/cmake/bin/cmake"}};
}

const PresetSelection VisiblePreset{.selected = true, .hidden = false, .in_presets_file = true};

std::vector<loader::SourcedPreset> configure_presets() {
    return {{.preset = {.name = "dev", .fields = presets::Json{{"name", "dev"}, {"binaryDir", "${sourceDir}/out"}}},
             .file = "CMakePresets.json"}};
}

}  // namespace

TEST(PresetsUse, TitleNamesTheActivePreset) {
    const auto title = window_title("/src/engine", "dev");
    EXPECT_TRUE(title.contains("engine"));
    EXPECT_TRUE(title.contains("dev"));
}

TEST(PresetsUse, TitleWithoutActivePresetIsTheProjectTitle) {
    EXPECT_EQ(window_title("/src/engine", ""), window_title("/src/engine"));
}

TEST(PresetsUse, ConfigurePresetReconfiguresWithIt) {
    const auto use = preset_use(normal_project(), PresetKind::Configure, "dev");
    ASSERT_TRUE(std::holds_alternative<ConfigureWithPreset>(use));
    EXPECT_EQ(std::get<ConfigureWithPreset>(use).name, "dev");
}

TEST(PresetsUse, BuildPresetRunsItsCommandInTheSourceFolderWithTheCachedCMake) {
    const auto use = preset_use(normal_project(), PresetKind::Build, "fast");
    ASSERT_TRUE(std::holds_alternative<RunPreset>(use));
    const auto& command = std::get<RunPreset>(use).command;
    EXPECT_EQ(command.program, "/opt/cmake/bin/cmake");
    EXPECT_EQ(command.arguments, (std::vector<std::string>{"--build", "--preset", "fast"}));
    EXPECT_EQ(command.working_folder, std::filesystem::path{"/src/engine"});
}

TEST(PresetsUse, TestPackageAndWorkflowPresetsRunTheirCommand) {
    for (const auto kind : {PresetKind::Test, PresetKind::Package, PresetKind::Workflow}) {
        EXPECT_TRUE(std::holds_alternative<RunPreset>(preset_use(normal_project(), kind, "ci")));
    }
}

TEST(PresetsUse, RunningACommandDisablesUseUntilItFinishes) {
    auto state = after_use(normal_project(), preset_use(normal_project(), PresetKind::Build, "fast"));
    EXPECT_TRUE(state.running);
    EXPECT_FALSE(preset_buttons(VisiblePreset, presets_mode(state)).use);
    EXPECT_TRUE(std::holds_alternative<NoUse>(preset_use(state, PresetKind::Build, "fast")));
    state = after_command(state);
    EXPECT_FALSE(state.running);
    EXPECT_TRUE(preset_buttons(VisiblePreset, presets_mode(state)).use);
}

TEST(PresetsUse, ConfigureUseDoesNotMarkACommandRunning) {
    const auto state = after_use(normal_project(), ConfigureWithPreset{"dev"});
    EXPECT_FALSE(state.running);
}

TEST(PresetsUse, ReconfigureWithAPresetMakesItActive) {
    const auto state = after_load(normal_project(), succeeded_load(tool::LoadKind::Reconfigure, "dev"));
    EXPECT_EQ(state.active, "dev");
}

TEST(PresetsUse, FailedReconfigureKeepsTheActivePreset) {
    auto state = normal_project();
    state.active = "dev";
    auto failed = succeeded_load(tool::LoadKind::Reconfigure, "release");
    failed.succeeded = false;
    EXPECT_EQ(after_load(state, failed).active, "dev");
}

TEST(PresetsUse, ConfigureWithoutPresetKeepsTheActivePreset) {
    auto state = normal_project();
    state.active = "dev";
    EXPECT_EQ(after_load(state, succeeded_load(tool::LoadKind::Reconfigure)).active, "dev");
}

TEST(PresetsUse, ProjectOpenedWithoutPresetHasNoActivePreset) {
    auto state = normal_project();
    state.active = "dev";
    EXPECT_EQ(after_load(state, succeeded_load(tool::LoadKind::Open)).active, "");
}

TEST(PresetsUse, LoadGivesTheSourceAndTheCMakeOfTheCache) {
    auto load = succeeded_load(tool::LoadKind::Open);
    load.source = "/src/other";
    load.cmake_command = std::filesystem::path{"/usr/bin/cmake"};
    const auto state = after_load(PresetsState{}, load);
    EXPECT_EQ(state.source, std::filesystem::path{"/src/other"});
    EXPECT_EQ(state.cmake_command, std::filesystem::path{"/usr/bin/cmake"});
}

TEST(PresetsUse, ReadOnlyProjectShowsPresetsButDisablesUseAndEdits) {
    auto load = succeeded_load(tool::LoadKind::Open);
    load.read_only = true;
    const auto state = after_load(normal_project(), load);
    EXPECT_EQ(preset_buttons(VisiblePreset, presets_mode(state)), PresetButtons{});
    EXPECT_TRUE(std::holds_alternative<NoUse>(preset_use(state, PresetKind::Configure, "dev")));
    EXPECT_TRUE(std::holds_alternative<NoUse>(preset_use(state, PresetKind::Build, "fast")));
}

TEST(PresetsUse, CMakeCommandIsTheOneOfTheCache) {
    const std::vector<cmake::CacheEntry> cache{{.name = "CMAKE_BUILD_TYPE", .value = "Debug"},
                                               {.name = "CMAKE_COMMAND", .type = "INTERNAL", .value = "/usr/bin/cmake"}};
    EXPECT_EQ(cmake_command_of(cache), std::filesystem::path{"/usr/bin/cmake"});
    EXPECT_EQ(cmake_command_of({}), std::nullopt);
}

// Real cmake: configures a project with a preset into its binaryDir, and runs a command with QProcess.
namespace {

std::filesystem::path fresh_folder(const std::string& name) {
    const auto folder = agentic_cmake::tests::process_temp_folder() / "gui_tests" / name;
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    return folder;
}

void write_file(const std::filesystem::path& file, const std::string& text) { std::ofstream{file} << text; }

// Runs the events of the test's QCoreApplication until the command has finished, 30 s at most.
void wait_for_exit(const std::optional<int>& exit_code) {
    QElapsedTimer timer;
    timer.start();
    while (!exit_code && timer.elapsed() < 30'000) {
        QCoreApplication::processEvents(QEventLoop::WaitForMoreEvents, 100);
    }
}

}  // namespace

// Writes the File API query in the binaryDir of the preset, in a folder of its own.
TEST(PresetsUseDisk, PresetSourceRunsCMakeWithThePresetInTheSourceFolder) {
    std::optional<cmake::ConfigureCommand> received;
    const auto run = [&](const cmake::ConfigureCommand& command) -> std::expected<std::string, std::string> {
        received = command;
        return std::unexpected("CMake Error: broken");
    };
    const auto folder = fresh_folder("PresetSourceRunsCMakeWithThePresetInTheSourceFolder");
    const auto source = preset_project_source(folder, configure_presets(), "dev", run,
                                              {.system_name = "Linux", .environment = {}});
    const auto loaded = source->load();
    ASSERT_FALSE(loaded.has_value());
    EXPECT_TRUE(loaded.error().output.contains("CMake Error: broken"));
    ASSERT_TRUE(received.has_value());
    EXPECT_EQ(received->arguments, (std::vector<std::string>{"--preset", "dev"}));
    EXPECT_EQ(received->working_folder, folder);
}

TEST(PresetsUseDisk, PresetSourceLoadsTheProjectFromTheBinaryDirOfThePreset) {
    const auto source = fresh_folder("PresetSourceLoadsTheProjectFromTheBinaryDirOfThePreset");
    write_file(source / "CMakeLists.txt",
               "cmake_minimum_required(VERSION 3.25)\nproject(Demo LANGUAGES NONE)\nadd_custom_target(tool)\n");
    write_file(source / "CMakePresets.json",
               R"({"version": 6, "configurePresets": [{"name": "dev", "binaryDir": "${sourceDir}/out/dev"}]})");
    const auto presets = loader::load_presets(loader::local_file_reader(source));
    const auto loaded = preset_project_source(source, presets.of(PresetKind::Configure), "dev")->load();
    ASSERT_TRUE(loaded.has_value()) << loaded.error().message;
    EXPECT_EQ(loaded->build_folder, source / "out" / "dev");
    EXPECT_FALSE(loaded->read_only);
    EXPECT_NE(cmake_command_of(loaded->variables), std::nullopt);
    EXPECT_FALSE(loaded->project.targets().empty());
}

TEST(PresetsUseDisk, CommandRunnerStreamsTheOutputThenTheExitCode) {
    const auto folder = fresh_folder("CommandRunnerStreamsTheOutputThenTheExitCode");
    std::vector<std::string> chunks;
    std::optional<int> exit_code;
    PresetCommandRunner runner([&](std::string chunk) { chunks.push_back(std::move(chunk)); },
                               [&](int code) { exit_code = code; });
    runner.start({.program = "cmake", .arguments = {"-E", "echo", "hello presets"}, .working_folder = folder});
    EXPECT_TRUE(runner.running());
    wait_for_exit(exit_code);
    ASSERT_EQ(exit_code, 0);
    EXPECT_FALSE(runner.running());
    std::string output;
    for (const auto& chunk : chunks) {
        output += chunk;
    }
    EXPECT_TRUE(output.contains("hello presets"));
}

TEST(PresetsUseDisk, CommandThatCannotStartFinishesWithAnError) {
    const auto folder = fresh_folder("CommandThatCannotStartFinishesWithAnError");
    std::vector<std::string> chunks;
    std::optional<int> exit_code;
    PresetCommandRunner runner([&](std::string chunk) { chunks.push_back(std::move(chunk)); },
                               [&](int code) { exit_code = code; });
    runner.start({.program = "/no/such/cmake", .arguments = {"--build"}, .working_folder = folder});
    wait_for_exit(exit_code);
    ASSERT_TRUE(exit_code.has_value());
    EXPECT_NE(*exit_code, 0);
    EXPECT_FALSE(chunks.empty());
    EXPECT_FALSE(runner.running());
}
