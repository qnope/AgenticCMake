#include "cmake/call_extent.h"

#include <algorithm>
#include <cstddef>
#include <string>

namespace agentic_cmake::cmake {

namespace {

int line_count(std::string_view text) {
    const auto newlines = static_cast<int>(std::ranges::count(text, '\n'));
    return text.empty() || text.back() == '\n' ? newlines : newlines + 1;
}

// The offset where the 1-based `line` starts; `line` is in the text.
std::size_t line_start(std::string_view text, int line) {
    std::size_t offset = 0;
    for (int current = 1; current < line; ++current) {
        offset = text.find('\n', offset) + 1;
    }
    return offset;
}

// The length of the `[==[` that opens a bracket at `at`, or 0 when there is none.
std::size_t bracket_open_length(std::string_view text, std::size_t at) {
    if (at >= text.size() || text[at] != '[') {
        return 0;
    }
    const auto end = text.find_first_not_of('=', at + 1);
    return end != std::string_view::npos && text[end] == '[' ? end - at + 1 : 0;
}

// The offset after the bracket argument or comment whose `[==[` of `open_length` is at `at`.
std::size_t skip_bracket(std::string_view text, std::size_t at, std::size_t open_length) {
    const auto close = "]" + std::string(open_length - 2, '=') + "]";
    const auto end = text.find(close, at + open_length);
    return end == std::string_view::npos ? text.size() : end + close.size();
}

// The offset after the quoted argument that starts at `at`.
std::size_t skip_quoted(std::string_view text, std::size_t at) {
    for (auto i = at + 1; i < text.size(); ++i) {
        if (text[i] == '\\') {
            ++i;
        } else if (text[i] == '"') {
            return i + 1;
        }
    }
    return text.size();
}

// The offset after the line or bracket comment whose `#` is at `at`.
std::size_t skip_comment(std::string_view text, std::size_t at) {
    if (const auto open_length = bracket_open_length(text, at + 1)) {
        return skip_bracket(text, at + 1, open_length);
    }
    return std::min(text.find('\n', at), text.size());
}

// The offset of the `)` that closes the first `(` from `start`, or nothing when it is never closed.
std::optional<std::size_t> closing_parenthesis(std::string_view text, std::size_t start) {
    int depth = 0;
    std::size_t i = start;
    while (i < text.size()) {
        const char c = text[i];
        if (c == '#') {
            i = skip_comment(text, i);
        } else if (c == '"') {
            i = skip_quoted(text, i);
        } else if (const auto open_length = bracket_open_length(text, i)) {
            i = skip_bracket(text, i, open_length);
        } else {
            depth += c == '(' ? 1 : 0;
            if (c == ')' && depth > 0 && --depth == 0) {
                return i;
            }
            ++i;
        }
    }
    return std::nullopt;
}

}  // namespace

std::optional<int> call_last_line(std::string_view text, int first_line) {
    const int last = line_count(text);
    if (first_line <= 0 || first_line > last) {
        return std::nullopt;
    }
    const auto start = line_start(text, first_line);
    const auto close = closing_parenthesis(text, start);
    if (!close) {
        return last;
    }
    return first_line + static_cast<int>(std::ranges::count(text.substr(start, *close - start), '\n'));
}

}  // namespace agentic_cmake::cmake
