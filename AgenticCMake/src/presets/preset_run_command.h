#pragma once

#include "presets/fwd_decls.h"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace agentic_cmake::presets {

// A program and its arguments, run without a shell in a working folder.
struct PresetRunCommand {
    std::string program;
    std::vector<std::string> arguments;
    std::filesystem::path working_folder;
};

// The command that runs the preset `name` of `kind`, in the source folder:
// `cmake --preset`, `cmake --build --preset`, `ctest --preset`,
// `cpack --preset` or `cmake --workflow --preset`. `cmake_command` is the
// CMAKE_COMMAND of the current cache, if any: cmake is then that program and
// ctest / cpack are next to it; without it, they are the programs of the PATH.
[[nodiscard]] PresetRunCommand preset_run_command(PresetKind kind, std::string_view name,
                                                  const std::filesystem::path& source,
                                                  const std::optional<std::filesystem::path>& cmake_command);

} // namespace agentic_cmake::presets
