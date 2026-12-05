#pragma once

#include "presets/fwd_decls.h"
#include "presets/preset_inheritance.h"

#include <expected>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace agentic_cmake::presets {

// The value of a variable of the process environment, or nothing when it is
// not set. Injected, so that the expansion never reads the real environment.
using EnvironmentLookup = std::function<std::optional<std::string>(std::string_view)>;

// What the macros of one preset expand to. host_system_name is the CMake host
// name ("Linux", "Windows", "Darwin"); file_dir is the folder of the presets
// file that declares the preset.
struct MacroContext {
    std::string source_dir;
    std::string file_dir;
    std::string preset_name;
    std::string generator;
    std::string host_system_name;
    ResolvedValues environment;
    EnvironmentLookup process_environment;
};

// `value` with each macro replaced: ${sourceDir}, ${sourceParentDir},
// ${sourceDirName}, ${presetName}, ${generator}, ${hostSystemName},
// ${fileDir}, ${dollar}, ${pathListSep}, $env{NAME} (the preset environment,
// then the process environment) and $penv{NAME} (the process environment).
// An unset variable is empty; an unknown macro is left as it is.
[[nodiscard]] std::string expand_macros(std::string_view value, const MacroContext& context);

// The host side of a macro expansion: everything but the preset itself.
struct MacroHost {
    std::string source_dir;
    std::string file_dir;
    std::string host_system_name;
    EnvironmentLookup process_environment;
};

// The expanded binaryDir of the configure preset `name` of
// `configure_presets`, inherited values included; a relative binaryDir is
// relative to the source folder. A preset without binaryDir gives
// "no binaryDir"; an inheritance error is given as it is.
[[nodiscard]] std::expected<std::string, std::string> resolve_binary_dir(const std::vector<Preset>& configure_presets,
                                                                         std::string_view name, const MacroHost& host);

} // namespace agentic_cmake::presets
