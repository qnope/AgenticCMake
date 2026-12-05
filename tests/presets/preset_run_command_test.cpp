#include "presets/preset_run_command.h"
#include "presets/presets_file.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace presets = agentic_cmake::presets;

namespace {

using presets::PresetKind;
using presets::PresetRunCommand;
using Arguments = std::vector<std::string>;

const std::filesystem::path Source{"/work/project"};
const std::filesystem::path CacheCmake{"/opt/cmake/bin/cmake"};

PresetRunCommand without_cache(PresetKind kind) {
    return presets::preset_run_command(kind, "ci", Source, std::nullopt);
}

PresetRunCommand with_cache(PresetKind kind) {
    return presets::preset_run_command(kind, "ci", Source, CacheCmake);
}

TEST(PresetRunCommand, ConfigureRunsCmakeWithThePreset) {
    const auto command = without_cache(PresetKind::Configure);
    EXPECT_EQ(command.program, "cmake");
    EXPECT_EQ(command.arguments, (Arguments{"--preset", "ci"}));
}

TEST(PresetRunCommand, BuildRunsCmakeBuildWithThePreset) {
    const auto command = without_cache(PresetKind::Build);
    EXPECT_EQ(command.program, "cmake");
    EXPECT_EQ(command.arguments, (Arguments{"--build", "--preset", "ci"}));
}

TEST(PresetRunCommand, TestRunsCtestWithThePreset) {
    const auto command = without_cache(PresetKind::Test);
    EXPECT_EQ(command.program, "ctest");
    EXPECT_EQ(command.arguments, (Arguments{"--preset", "ci"}));
}

TEST(PresetRunCommand, PackageRunsCpackWithThePreset) {
    const auto command = without_cache(PresetKind::Package);
    EXPECT_EQ(command.program, "cpack");
    EXPECT_EQ(command.arguments, (Arguments{"--preset", "ci"}));
}

TEST(PresetRunCommand, WorkflowRunsCmakeWorkflowWithThePreset) {
    const auto command = without_cache(PresetKind::Workflow);
    EXPECT_EQ(command.program, "cmake");
    EXPECT_EQ(command.arguments, (Arguments{"--workflow", "--preset", "ci"}));
}

TEST(PresetRunCommand, UsesTheNameOfThePreset) {
    const auto command = presets::preset_run_command(PresetKind::Configure, "release-linux", Source, std::nullopt);
    EXPECT_EQ(command.arguments, (Arguments{"--preset", "release-linux"}));
}

TEST(PresetRunCommand, RunsInTheSourceFolderForEveryKind) {
    for (const auto kind : presets::AllPresetKinds) {
        EXPECT_EQ(without_cache(kind).working_folder, Source);
        EXPECT_EQ(with_cache(kind).working_folder, Source);
    }
}

TEST(PresetRunCommand, WithACacheCmakeIsItsCmakeCommand) {
    EXPECT_EQ(with_cache(PresetKind::Configure).program, "/opt/cmake/bin/cmake");
    EXPECT_EQ(with_cache(PresetKind::Build).program, "/opt/cmake/bin/cmake");
    EXPECT_EQ(with_cache(PresetKind::Workflow).program, "/opt/cmake/bin/cmake");
}

TEST(PresetRunCommand, WithACacheCtestIsNextToItsCmake) {
    const auto command = with_cache(PresetKind::Test);
    EXPECT_EQ(command.program, "/opt/cmake/bin/ctest");
    EXPECT_EQ(command.arguments, (Arguments{"--preset", "ci"}));
}

TEST(PresetRunCommand, WithACacheCpackIsNextToItsCmake) {
    EXPECT_EQ(with_cache(PresetKind::Package).program, "/opt/cmake/bin/cpack");
}

TEST(PresetRunCommand, WithACacheCtestKeepsTheExtensionOfCmake) {
    const auto command = presets::preset_run_command(PresetKind::Test, "ci", Source,
                                                     std::filesystem::path{"C:/CMake/bin/cmake.exe"});
    EXPECT_EQ(command.program, "C:/CMake/bin/ctest.exe");
}

}  // namespace
