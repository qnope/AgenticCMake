#pragma once

#include <expected>
#include <string>
#include <string_view>

#include "model/pending_project.h"
#include "tool/fwd_decls.h"

namespace agentic_cmake::tool {

// Refused when a locked reuse of precompiled headers names the target `name`: renaming or deleting it would
// leave that call reusing a target that no longer exists.
std::expected<void, std::string> check_no_locked_reuse(const PendingProject& pending, std::string_view name);

// The pending project where every unlocked reuse of the precompiled headers of `name` reuses `new_name`; the
// targets whose reuse changed are marked changed.
PendingProject with_renamed_reuses(PendingProject pending, std::string_view name, const std::string& new_name);

// The pending project without the unlocked reuses of the precompiled headers of `name`, each with the warning
// "<target> reused the precompiled headers of <name>: the reuse is removed"; the locked ones are kept.
PendingProject without_reuses_of(PendingProject pending, std::string_view name);

}  // namespace agentic_cmake::tool
