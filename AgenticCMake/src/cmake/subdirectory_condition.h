#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "cmake/fwd_decls.h"

namespace agentic_cmake::cmake {

// The parent CMake file `text` where the `add_subdirectory(<directory> …)` call is wrapped in
// `if(<condition>)` … `endif()` at its place, the call indented by 4 spaces; when the call is
// already alone (comments aside) in an `if()` block with no `elseif()` / `else()`, that block is
// replaced instead; with no condition, that block becomes the bare call. Every other line is kept;
// the text is kept when the call is not found.
std::string set_subdirectory_condition(std::string_view text, std::string_view directory,
                                       const std::optional<BlockCondition>& condition);

}  // namespace agentic_cmake::cmake
