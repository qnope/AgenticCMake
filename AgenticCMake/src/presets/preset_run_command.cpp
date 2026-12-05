#include "presets/preset_run_command.h"

#include "presets/presets_file.h"

namespace agentic_cmake::presets {

namespace {

// The CMake tool `tool` ("cmake", "ctest" or "cpack"): the one of the PATH
// without a cache, else the one next to its cmake, with the same extension.
std::string tool_program(std::string_view tool, const std::optional<std::filesystem::path>& cmake_command) {
    if (!cmake_command) {
        return std::string(tool);
    }
    if (tool == "cmake") {
        return cmake_command->string();
    }
    auto program = *cmake_command;
    program.replace_filename(std::string(tool) + cmake_command->extension().string());
    return program.string();
}

std::string_view tool_of(PresetKind kind) {
    switch (kind) {
    case PresetKind::Test:
        return "ctest";
    case PresetKind::Package:
        return "cpack";
    case PresetKind::Configure:
    case PresetKind::Build:
    case PresetKind::Workflow:
        break;
    }
    return "cmake";
}

// The arguments before `--preset <name>`, such as `--build`.
std::vector<std::string> mode_arguments(PresetKind kind) {
    switch (kind) {
    case PresetKind::Build:
        return {"--build"};
    case PresetKind::Workflow:
        return {"--workflow"};
    case PresetKind::Configure:
    case PresetKind::Test:
    case PresetKind::Package:
        break;
    }
    return {};
}

} // namespace

PresetRunCommand preset_run_command(PresetKind kind, std::string_view name, const std::filesystem::path& source,
                                    const std::optional<std::filesystem::path>& cmake_command) {
    auto arguments = mode_arguments(kind);
    arguments.emplace_back("--preset");
    arguments.emplace_back(name);
    return {.program = tool_program(tool_of(kind), cmake_command),
            .arguments = std::move(arguments),
            .working_folder = source};
}

} // namespace agentic_cmake::presets
