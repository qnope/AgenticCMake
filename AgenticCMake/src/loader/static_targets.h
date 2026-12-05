#pragma once

#include "cmake/command_parser.h"
#include "loader/static_commands.h"
#include "loader/static_variables.h"

namespace agentic_cmake::loader {

// add_executable, add_library and add_custom_target: a target, an imported (external) one, or an alias.
// A name, or a library type, that depends on an unknown value makes the target conditional. A target
// named from an unknown value keeps its raw text, suffixed outside the root by its directory
// (`${NAME} (b)`), and by its directory and line when its directory already holds one of that name, so
// that each call gives its own target.
void run_add(const cmake::CommandCall& call, const Values& args, const Scope& scope, ReadState& state);

// target_link_libraries(target items...): the items are kept as written, those of unknown value noted.
// A target or an item named from an unknown value is the last target of that raw name defined in the
// same directory, if any.
void run_link(const Values& args, const Scope& scope, ReadState& state);

// A `target_*` call of `is_settings_command`: its values, as expanded, are added to the declared settings
// of the target, unless the target is not defined or is imported.
void run_settings(const cmake::CommandCall& call, const Values& args, const Scope& scope, ReadState& state);

}  // namespace agentic_cmake::loader
