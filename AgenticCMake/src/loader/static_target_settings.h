#pragma once

#include <span>
#include <string>
#include <string_view>

#include "cmake/command_parser.h"
#include "model/target_settings.h"

namespace agentic_cmake::loader {

// Whether `command` is one of the `target_*` commands whose values are declared settings:
// target_link_libraries, target_compile_features, target_compile_definitions,
// target_include_directories, target_compile_options, target_sources and target_precompile_headers.
bool is_settings_command(std::string_view command);

// The declared settings that the call `command(target values...)` writes, `values` without the target
// name. Each value has the visibility of the keyword before it (none without keyword; LINK_PUBLIC,
// LINK_PRIVATE and LINK_INTERFACE_LIBRARIES count as PUBLIC, PRIVATE and INTERFACE). The keywords
// SYSTEM, BEFORE, AFTER, the link qualifiers debug, optimized, general, and in target_sources a FILE_SET
// with its name, TYPE, BASE_DIRS and their values are not values: only the values after FILES are.
// The arguments of an unquoted generator expression split at its spaces form one value, joined with `;`
// as CMake stores it (in add_settings too). target_precompile_headers writes its headers, or with
// `REUSE_FROM <other>` the reuse `<other>` without visibility.
model::TargetSettings call_settings(std::string_view command, std::span<const std::string> values);

// The PRIVATE sources that add_executable or add_library (`is_library`) declares with `values`, the
// arguments after the target name: the target type and the other keywords are no sources.
model::TargetSettings add_settings(bool is_library, std::span<const std::string> values);

// The lock of a call written with `arguments`: Written when an argument holds `${`, `$<` or `@` or is
// FILE_SET (a value written `$<$<CONFIG:…>:v>` or `$<$<NOT:$<CONFIG:…>>:v>`, `v` without `${`, `$<` nor `@`,
// does not count), else Block when the call is `in_block`, else OtherFile when it is in `other_file`, else None.
model::CallLock call_lock(std::span<const cmake::Argument> arguments, bool in_block, bool other_file);

// Gives each value of `settings` the call `call`; unless the call is Written, a value written
// `$<$<CONFIG:…>:v>` or `$<$<NOT:$<CONFIG:…>>:v>` becomes `v` with its configuration term.
void set_call(model::TargetSettings& settings, const model::DeclaringCall& call);

// Puts each value of `settings` in the branch `branch`.
void set_branch(model::TargetSettings& settings, const model::ChainBranch& branch);

// Whether the argument `argument` is written with a variable (`${`, `@`) or a generator expression (`$<`).
bool has_variable(const cmake::Argument& argument);

// Appends each category of `added` to the one of `settings`.
void append_settings(model::TargetSettings& settings, const model::TargetSettings& added);

}  // namespace agentic_cmake::loader
