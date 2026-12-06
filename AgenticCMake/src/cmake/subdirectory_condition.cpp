#include "cmake/subdirectory_condition.h"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

#include "cmake/block_condition.h"
#include "cmake/call_extent.h"
#include "cmake/command_parser.h"

namespace agentic_cmake::cmake {

namespace {

constexpr std::string_view BlockIndent = "    ";

// The lines of `text`, each with its newline when it has one.
std::vector<std::string> split_lines(std::string_view text) {
    std::vector<std::string> lines;
    std::size_t start = 0;
    while (start < text.size()) {
        const auto end = std::min(text.find('\n', start), text.size() - 1);
        lines.emplace_back(text.substr(start, end - start + 1));
        start = end + 1;
    }
    return lines;
}

std::string join(const std::vector<std::string>& lines) {
    std::string text;
    for (const auto& line : lines) {
        text += line;
    }
    return text;
}

std::string indent_of(const std::string& line) {
    return line.substr(0, line.find_first_not_of(" \t"));
}

// The 1-based first and last lines of a piece of the file.
struct LineSpan {
    int first = 0;
    int last = 0;
};

// The lines of the `if()` block that holds only the call `calls[index]` (comments aside), with no
// `elseif()` / `else()`; nothing when the call is not alone in such a block.
std::optional<LineSpan> enclosing_block(std::string_view text, const std::vector<CommandCall>& calls,
                                        std::size_t index) {
    if (index == 0 || index + 1 >= calls.size() || calls[index - 1].name != "if" ||
        calls[index + 1].name != "endif") {
        return std::nullopt;
    }
    const auto last = call_last_line(text, calls[index + 1].line);
    return last ? std::optional(LineSpan{.first = calls[index - 1].line, .last = *last}) : std::nullopt;
}

// The lines of `call`, their common indent (the one of the first line) replaced by `indent`.
std::vector<std::string> reindented(const std::vector<std::string>& lines, LineSpan call, const std::string& indent) {
    const auto old_indent = indent_of(lines[call.first - 1]).size();
    std::vector<std::string> result;
    for (int line = call.first; line <= call.last; ++line) {
        const auto& text = lines[line - 1];
        const auto strip = std::min(old_indent, indent_of(text).size());
        result.push_back(indent + text.substr(strip));
    }
    return result;
}

// The new lines of the call: wrapped in `if(<condition>)` … `endif()` when there is a condition.
std::vector<std::string> call_lines(const std::vector<std::string>& lines, LineSpan call, const std::string& indent,
                                    const std::optional<BlockCondition>& condition) {
    if (!condition) {
        return reindented(lines, call, indent);
    }
    std::vector<std::string> result{indent + "if(" + block_condition_text(*condition) + ")"};
    std::ranges::copy(reindented(lines, call, indent + std::string(BlockIndent)), std::back_inserter(result));
    result.push_back(indent + "endif()");
    return result;
}

}  // namespace

std::string set_subdirectory_condition(std::string_view text, std::string_view directory,
                                       const std::optional<BlockCondition>& condition) {
    const auto calls = parse_commands(text);
    const auto found = std::ranges::find_if(calls, [directory](const CommandCall& call) {
        return call.name == "add_subdirectory" && !call.arguments.empty() && call.arguments.front().value == directory;
    });
    const auto call_last = found == calls.end() ? std::nullopt : call_last_line(text, found->line);
    if (!call_last) {
        return std::string(text);
    }
    const LineSpan call{.first = found->line, .last = *call_last};
    const auto replaced = enclosing_block(text, calls, static_cast<std::size_t>(found - calls.begin())).value_or(call);
    auto lines = split_lines(text);
    auto new_lines = call_lines(lines, call, indent_of(lines[replaced.first - 1]), condition);
    for (auto& line : new_lines) {
        if (!line.ends_with('\n')) {
            line += '\n';
        }
    }
    // The last line of the file keeps its lack of newline.
    if (!lines[replaced.last - 1].ends_with('\n')) {
        new_lines.back().pop_back();
    }
    lines.erase(lines.begin() + (replaced.first - 1), lines.begin() + replaced.last);
    lines.insert(lines.begin() + (replaced.first - 1), new_lines.begin(), new_lines.end());
    return join(lines);
}

}  // namespace agentic_cmake::cmake
