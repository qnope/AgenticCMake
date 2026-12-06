#pragma once

#include <expected>
#include <string>
#include <string_view>

#include "tool/fwd_decls.h"

namespace agentic_cmake::tool {

// Accepts a name made of one or more segments of `A-Z a-z 0-9 _ . + -` separated by `::`, with no empty
// segment; otherwise refused with "The alias name is empty" or the message of a character CMake does not
// accept. A namespace is checked by this rule alone.
std::expected<void, std::string> check_alias_segments(std::string_view name);

// Accepts a new alias name that passes check_alias_segments and names no target nor alias of the pending
// project; otherwise refused with the message that says why.
std::expected<void, std::string> check_alias_name(const PendingProject& pending, std::string_view name);

}  // namespace agentic_cmake::tool
