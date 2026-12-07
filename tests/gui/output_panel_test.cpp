#include <gtest/gtest.h>

#include "cmake/configure_command.h"
#include "gui/output_panel.h"

using namespace agentic_cmake;
using namespace agentic_cmake::gui;

namespace {

const presets::PresetRunCommand BuildCommand{
    .program = "/usr/bin/cmake", .arguments = {"--build", "--preset", "dev"}, .working_folder = "/src"};

}  // namespace

TEST(OutputText, StartedCommandShowsItsCommandLine) {
    EXPECT_EQ(output_text(OutputLog{.command = BuildCommand}), "/usr/bin/cmake --build --preset dev\n");
}

TEST(OutputText, CommandLineThenOutputChunksThenExitCode) {
    const OutputLog log{.command = BuildCommand, .chunks = {"[1/2] a\n", "[2/2] b\n"}, .exit_code = 0};
    EXPECT_EQ(output_text(log), "/usr/bin/cmake --build --preset dev\n[1/2] a\n[2/2] b\nExit code: 0\n");
}

TEST(OutputText, ExitCodeStartsOnItsOwnLine) {
    const OutputLog log{.command = BuildCommand, .chunks = {"error"}, .exit_code = 2};
    EXPECT_EQ(output_text(log), "/usr/bin/cmake --build --preset dev\nerror\nExit code: 2\n");
}

TEST(OutputText, ArgumentWithASpaceIsQuoted) {
    const OutputLog log{
        .command = {.program = "/opt/my cmake/ctest", .arguments = {"--preset", "dev"}, .working_folder = "/src"}};
    EXPECT_EQ(output_text(log), "\"/opt/my cmake/ctest\" --preset dev\n");
}

TEST(OutputLog, AppendedChunksAndFinishBuildTheLog) {
    OutputLog log = start_output(BuildCommand);
    log = append_output(std::move(log), "out");
    log = finish_output(std::move(log), 1);
    EXPECT_EQ(output_text(log), "/usr/bin/cmake --build --preset dev\nout\nExit code: 1\n");
}

TEST(OutputText, ConfigureShowsItsCommandLineThenTheWholeOutput) {
    const cmake::ConfigureCommand configure{.program = "/usr/bin/cmake", .arguments = {"-S", "/src", "-B", "/build"}};
    EXPECT_EQ(output_text(configure_output(configure, "-- Configuring done\n-- Generating done\n")),
              "/usr/bin/cmake -S /src -B /build\n-- Configuring done\n-- Generating done\n");
}

TEST(OutputText, EditWarningsAreAddedAfterTheLog) {
    OutputLog log = finish_output(append_output(start_output(BuildCommand), "out\n"), 0);
    log = append_warnings(std::move(log), "Cannot move a: b\n");
    EXPECT_EQ(output_text(log), "/usr/bin/cmake --build --preset dev\nout\nExit code: 0\nCannot move a: b\n");
}
