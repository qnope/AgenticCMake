#pragma once

#include <cstddef>
#include <string>
#include <string_view>

#include "model/pending_project.h"
#include "tool/fwd_decls.h"

namespace agentic_cmake::tool {

// The value edits of the category Aliases, on an editable library or executable of the project.

// Adds the alias `alias` to the target and maps it to the target. Refused for a target that is external, not
// editable or a utility, and for a name refused by check_alias_name.
EditResult add_alias(const PendingProject& pending, std::string_view target, std::string alias);

// Renames the unlocked alias at `index` of the target, and every unlocked link that names it. Refused for a
// locked alias, an alias that a locked link names, and a name refused by check_alias_name.
EditResult rename_alias(const PendingProject& pending, std::string_view target, std::size_t index,
                        std::string alias);

// Removes the unlocked alias at `index` of the target, and links the target by its name wherever an unlocked link
// named the alias. Refused for a locked alias and an alias that a locked link names.
EditResult remove_alias(const PendingProject& pending, std::string_view target, std::size_t index);

// Always refused: an alias has no visibility.
EditResult change_alias_visibility();

}  // namespace agentic_cmake::tool
