#pragma once

#include "cmake/command_parser.h"
#include "loader/static_commands.h"
#include "loader/static_conditions.h"
#include "loader/static_scopes.h"
#include "loader/static_variables.h"

namespace agentic_cmake::loader {

// add_executable, add_library and add_custom_target: a target, an imported (external) one, or an alias.
// A name, or a library type, that depends on an unknown value makes the target conditional. A target
// named from an unknown value keeps its raw text, suffixed outside the root by its directory
// (`${NAME} (b)`), and by its directory and line when its directory already holds one of that name, so
// that each call gives its own target.
void run_add(const cmake::CommandCall& call, const Values& args, const Scope& scope, ReadState& state);

// add_library(name ALIAS target) or add_executable(name ALIAS target): the alias name, as expanded, is added
// to the declared aliases of the target with its call, unless the target is not defined or is imported.
// Does not add the alias to the aliases of the project: a call in a body that is not run declares it too.
void declare_alias(const cmake::CommandCall& call, const Values& args, const Scope& scope, ReadState& state);

// Whether `values`, the arguments of an add_library or add_executable call, define an alias.
bool is_alias(const Values& values);

// target_link_libraries(target items...): the items are kept as written, those of unknown value noted.
// A target or an item named from an unknown value is the last target of that raw name defined in the
// same directory, if any.
void run_link(const Values& args, const Scope& scope, ReadState& state);

// A `target_*` call of `is_settings_command`: its values, as expanded, are added to the declared settings
// of the target, unless the target is not defined or is imported.
void run_settings(const cmake::CommandCall& call, const Values& args, const Scope& scope, ReadState& state);

// Reads the recognized chain `chain`, the if() block `branches` of `calls` at `lines`, outside any other block
// of `scope`: when its target is a target of the project defined in the file of `scope`, the target records
// the chain and its lines, and the values of the calls of every branch, whatever its condition, are added to
// its declared settings with their branch, unlocked unless call_lock (out of any block) locks them. Gives
// false, reading nothing, for any other target.
bool run_chain(const Calls& calls, const IfBranches& branches, const RecognizedChain& chain, model::ChainLines lines,
               const Scope& scope, ReadState& state);

}  // namespace agentic_cmake::loader
