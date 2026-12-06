#pragma once

#include "model/fwd_decls.h"

namespace agentic_cmake::loader {

// The project `loaded` by running cmake, where each target takes the declared settings of the target of
// the same name in the project `read` by the static reader (a target `read` does not have keeps empty
// declared settings), chains and chain lines, each directory takes the condition of the directory of the same path in
// `read`, and the project takes the aliases and the declared options of `read` (the File API does not list
// them). A directory of `read` that cmake did not read (its add_subdirectory is under a condition that was
// false) is added under its parent with its condition and its targets, marked conditional.
// Everything else of `loaded`, its effective settings included, is kept.
model::Project with_declared_settings(const model::Project& loaded, const model::Project& read);

}  // namespace agentic_cmake::loader
