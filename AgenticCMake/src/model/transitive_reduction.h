#pragma once

#include "model/fwd_decls.h"

namespace agentic_cmake::model {

// The project without its transitive dependencies: a dependency of A on C is dropped when another direct
// dependency B of A reaches C through targets of the project, unless B also reaches A (a cycle).
// A name that is not a target of the project links nothing and is never dropped. The other dependencies keep their order;
// the targets, their other fields and the directories are unchanged.
Project without_transitive_dependencies(const Project& project);

}  // namespace agentic_cmake::model
