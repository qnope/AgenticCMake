#pragma once

#include <string_view>

#include "model/pending_project.h"
#include "tool/fwd_decls.h"

namespace agentic_cmake::tool {

// Puts every library of the project in the namespace `ns`, in one edit: each editable library that is not
// external and has no alias `ns::<name>` yet gets it, and every unlocked link to `<name>` becomes `ns::<name>`;
// locked links and the dependencies stay. Refused, changing nothing, for a namespace refused by
// check_alias_segments, when no library gets a new alias, and when one `ns::<name>` is already a target or an
// alias of another target.
EditResult add_namespace(const PendingProject& pending, std::string_view ns);

}  // namespace agentic_cmake::tool
