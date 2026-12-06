#include "cmake/option_edit.h"

#include <algorithm>
#include <cstddef>
#include <set>
#include <utility>
#include <vector>

#include "cmake/call_extent.h"
#include "cmake/command_parser.h"
#include "cmake/kept_lines.h"

namespace agentic_cmake::cmake {

namespace {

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

// +1 for a call that opens a block body, -1 for one that closes it, else 0.
int block_depth_change(const std::string& name) {
    static const std::set<std::string, std::less<>> Openers{"if", "foreach", "while", "function", "macro"};
    static const std::set<std::string, std::less<>> Closers{"endif", "endforeach", "endwhile", "endfunction",
                                                            "endmacro"};
    return Openers.contains(name) ? 1 : Closers.contains(name) ? -1 : 0;
}

// The calls of `text` that are not inside an `if()`, loop, function or macro body.
std::vector<CommandCall> unconditional_calls(std::string_view text) {
    std::vector<CommandCall> calls;
    int depth = 0;
    for (auto& call : parse_commands(text)) {
        const int change = block_depth_change(call.name);
        if (depth == 0 && change == 0) {
            calls.push_back(std::move(call));
        }
        depth = std::max(0, depth + change);
    }
    return calls;
}

// The last line of the last call named `name` among `calls`, or 0 when there is none.
int last_line_of_last(std::string_view text, const std::vector<CommandCall>& calls, std::string_view name) {
    const auto last = std::ranges::find_last(calls, name, &CommandCall::name);
    return last.empty() ? 0 : call_last_line(text, last.begin()->line).value_or(0);
}

std::string escaped_quoted(std::string_view value) {
    std::string text = "\"";
    for (const char c : value) {
        if (c == '"' || c == '\\') {
            text += '\\';
        }
        text += c;
    }
    return text + '"';
}

}  // namespace

std::string option_call_text(const OptionCall& option) {
    return "option(" + option.name + " " + escaped_quoted(option.help) + (option.default_on ? " ON)" : " OFF)");
}

std::string add_option(std::string_view text, const OptionCall& option) {
    const auto calls = unconditional_calls(text);
    int after = last_line_of_last(text, calls, "option");
    if (after == 0) {
        after = last_line_of_last(text, calls, "project");
    }
    auto lines = split_lines(text);
    if (after > 0 && !lines[after - 1].ends_with('\n')) {
        lines[after - 1] += '\n';
    }
    lines.insert(lines.begin() + after, option_call_text(option) + "\n");
    return join(lines);
}

std::string replace_option(std::string_view text, int first_line, const std::optional<OptionCall>& option) {
    const auto last_line = call_last_line(text, first_line);
    if (!last_line) {
        return std::string(text);
    }
    auto lines = split_lines(text);
    if (!option) {
        const auto removed = removed_option_lines(text, first_line);
        std::string kept;
        for (int line = 1; line <= static_cast<int>(lines.size()); ++line) {
            kept += removed.contains(line) ? "" : lines[line - 1];
        }
        return kept;
    }
    const auto first = lines.begin() + (first_line - 1);
    const auto last = lines.begin() + *last_line;
    const auto newline = (last - 1)->ends_with('\n') ? "\n" : "";
    const auto indent = first->substr(0, first->find_first_not_of(" \t"));
    *first = indent + option_call_text(*option) + newline;
    lines.erase(first + 1, last);
    return join(lines);
}

std::set<int> removed_option_lines(std::string_view text, int first_line) {
    const auto last_line = call_last_line(text, first_line);
    if (!last_line) {
        return {};
    }
    std::set<int> removed;
    for (int line = first_line; line <= *last_line; ++line) {
        removed.insert(line);
    }
    if (is_blank_line(text, first_line - 1) && is_blank_line(text, *last_line + 1)) {
        removed.insert(*last_line + 1);
    }
    return removed;
}

}  // namespace agentic_cmake::cmake
