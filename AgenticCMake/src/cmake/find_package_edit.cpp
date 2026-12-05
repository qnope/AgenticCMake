#include "cmake/find_package_edit.h"

#include <algorithm>
#include <cstddef>
#include <set>
#include <utility>
#include <vector>

#include "cmake/call_extent.h"
#include "cmake/command_parser.h"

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

bool finds(const CommandCall& call, std::string_view package) {
    return call.name == "find_package" && !call.arguments.empty() && call.arguments.front().value == package;
}

// The last line of the last call named `name` among `calls`, or 0 when there is none.
int last_line_of_last(std::string_view text, const std::vector<CommandCall>& calls, std::string_view name) {
    const auto last = std::ranges::find_last(calls, name, &CommandCall::name);
    return last.empty() ? 0 : call_last_line(text, last.begin()->line).value_or(0);
}

std::string join(const std::vector<std::string>& lines) {
    std::string text;
    for (const auto& line : lines) {
        text += line;
    }
    return text;
}

}  // namespace

std::string add_find_package(std::string_view text, std::string_view package) {
    const auto calls = unconditional_calls(text);
    if (std::ranges::any_of(calls, [&](const CommandCall& call) { return finds(call, package); })) {
        return std::string(text);
    }
    int after = last_line_of_last(text, calls, "find_package");
    if (after == 0) {
        after = last_line_of_last(text, calls, "project");
    }
    auto lines = split_lines(text);
    if (after > 0 && !lines[after - 1].ends_with('\n')) {
        lines[after - 1] += '\n';
    }
    lines.insert(lines.begin() + after, "find_package(" + std::string(package) + " CONFIG REQUIRED)\n");
    return join(lines);
}

std::string remove_find_package(std::string_view text, std::string_view package) {
    auto lines = split_lines(text);
    std::vector<bool> removed(lines.size(), false);
    for (const auto& call : unconditional_calls(text)) {
        if (finds(call, package)) {
            const int last = call_last_line(text, call.line).value_or(call.line);
            std::fill(removed.begin() + call.line - 1, removed.begin() + last, true);
        }
    }
    std::vector<std::string> kept;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        if (!removed[i]) {
            kept.push_back(std::move(lines[i]));
        }
    }
    return join(kept);
}

}  // namespace agentic_cmake::cmake
