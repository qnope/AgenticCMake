#include "cmake/call_lines.h"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <set>
#include <utility>

#include "cmake/call_extent.h"

namespace agentic_cmake::cmake {

namespace {

// +1 for a call that opens a block body, -1 for one that closes it, else 0.
int block_depth_change(const std::string& name) {
    static const std::set<std::string, std::less<>> Openers{"if", "foreach", "while", "function", "macro"};
    static const std::set<std::string, std::less<>> Closers{"endif", "endforeach", "endwhile", "endfunction",
                                                            "endmacro"};
    return Openers.contains(name) ? 1 : Closers.contains(name) ? -1 : 0;
}

}  // namespace

std::vector<LocatedCall> located_calls(std::string_view text) {
    std::vector<LocatedCall> calls;
    int depth = 0;
    for (auto& call : parse_commands(text)) {
        const int change = block_depth_change(call.name);
        const int last = call_last_line(text, call.line).value_or(call.line);
        calls.push_back({.call = std::move(call), .last_line = last, .unconditional = depth == 0 && change == 0});
        depth = std::max(0, depth + change);
    }
    return calls;
}

Lines::Lines(std::string_view text) {
    for (std::size_t start = 0; start < text.size();) {
        const auto end = std::min(text.find('\n', start), text.size() - 1);
        lines_.emplace_back(text.substr(start, end - start + 1));
        start = end + 1;
    }
}

void Lines::replace(int first, int last, const std::optional<std::string>& call) {
    const auto begin = lines_.begin() + (first - 1);
    const auto end = lines_.begin() + last;
    std::vector<std::string> replacement;
    if (call) {
        const auto& first_line = *begin;
        const auto indent = first_line.substr(0, first_line.find_first_not_of(" \t"));
        replacement.push_back(indent + *call + (std::prev(end)->ends_with('\n') ? "\n" : ""));
    }
    lines_.insert(lines_.erase(begin, end), replacement.begin(), replacement.end());
}

void Lines::insert_after(int after, const std::string& line) {
    if (after > 0 && !lines_[after - 1].ends_with('\n')) {
        lines_[after - 1] += '\n';
    }
    lines_.insert(lines_.begin() + after, line);
}

std::string Lines::text() const {
    std::string result;
    for (const auto& line : lines_) {
        result += line;
    }
    return result;
}

std::string argument_text(const Argument& argument) {
    if (argument.kind == ArgumentKind::Bracket) {
        return "[[" + argument.value + "]]";
    }
    if (argument.kind == ArgumentKind::Unquoted) {
        return argument.value;
    }
    std::string quoted = "\"";
    for (const char character : argument.value) {
        quoted += character == '"' || character == '\\' ? std::string{'\\', character} : std::string{character};
    }
    return quoted + '"';
}

std::string joined(const std::vector<Argument>& arguments) {
    std::string text;
    for (const auto& argument : arguments) {
        text += (text.empty() ? "" : " ") + argument_text(argument);
    }
    return text;
}

Argument unquoted(std::string_view value) { return {.value = std::string{value}, .kind = ArgumentKind::Unquoted}; }

}  // namespace agentic_cmake::cmake
