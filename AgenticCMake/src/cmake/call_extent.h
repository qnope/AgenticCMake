#pragma once

#include <optional>
#include <string_view>

namespace agentic_cmake::cmake {

// The 1-based last line of the command call that starts on `first_line` of `text`: the line of
// the `)` that closes its `(`. Parentheses in quoted and bracket arguments and in comments do not
// count; a call never closed ends on the last line. Nothing when `first_line` is not in the text.
std::optional<int> call_last_line(std::string_view text, int first_line);

}  // namespace agentic_cmake::cmake
