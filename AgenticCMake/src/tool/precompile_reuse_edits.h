#pragma once

#include <string_view>

#include "model/pending_project.h"
#include "tool/fwd_decls.h"

namespace agentic_cmake::tool {

// The edits of the reuse of precompiled headers: target_precompile_headers(<target> REUSE_FROM <other>).

// Sets the reuse of the target to `other`, in place of its unlocked reuse. Refused when the target or `other` is
// not a target of the project, is external or is an interface library, when `other` is the target itself or has
// no precompiled header of its own, when the target has precompiled headers of its own, and when the current
// reuse is locked.
EditResult set_precompile_reuse(const PendingProject& pending, std::string_view target, std::string_view other);

// Removes the unlocked reuse of the target. Refused when the target is not part of the project, has no reuse, or
// its reuse is locked.
EditResult remove_precompile_reuse(const PendingProject& pending, std::string_view target);

}  // namespace agentic_cmake::tool
