#pragma once

#include <optional>
#include <set>
#include <string>
#include <string_view>

#include "cmake/fwd_decls.h"

namespace agentic_cmake::cmake {

// The lines `range` of `text` that are kept as written: every line but the blank ones and the `excluded` ones,
// without their common indentation, joined by `\n`; empty when none is left.
std::string kept_lines(std::string_view text, const LineRange& range, const std::set<int>& excluded);

// The comment lines directly above a line of a text (no blank line between): the first of them and their text,
// joined by `\n`.
struct CommentLines {
    int first_line = 0;
    std::string text{};
};

// The comment lines of `text` directly above its 1-based line `line`; none when the line above is not a
// comment.
std::optional<CommentLines> comment_above(std::string_view text, int line);

// Whether the 1-based line `line` of `text` is blank; a line out of the text is not.
bool is_blank_line(std::string_view text, int line);

}  // namespace agentic_cmake::cmake
