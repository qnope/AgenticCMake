#pragma once

#include "model/fwd_decls.h"

namespace agentic_cmake::model {

// The project without its external targets and without the dependencies of its targets on them.
// The directories keep their paths, parents and subdirectories; their target lists lose the external targets.
Project without_external_targets(const Project& project);

}  // namespace agentic_cmake::model
