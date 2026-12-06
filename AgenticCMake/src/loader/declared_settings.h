#pragma once

#include "model/project.h"

namespace agentic_cmake::loader {

// The project `loaded` by running cmake, where each target takes the declared settings of the target of
// the same name in the project `read` by the static reader, its resources included, and its AUTO* states (a
// target `read` does not have keeps empty declared settings and the default AUTO* states), and the project
// takes the aliases and the AUTO* switches of `read` (the File API gives neither).
// Everything else of `loaded`, its effective settings included, is kept.
model::Project with_declared_settings(const model::Project& loaded, const model::Project& read);

}  // namespace agentic_cmake::loader
