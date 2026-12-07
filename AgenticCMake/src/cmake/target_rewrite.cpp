#include "cmake/target_rewrite.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <ranges>
#include <set>
#include <utility>

#include "cmake/call_extent.h"
#include "cmake/command_parser.h"

namespace agentic_cmake::cmake {

namespace {

// The commands that follow the `add_*` call, in the order they are written.
constexpr std::array<std::string_view, 7> CallOrder = {
    "target_sources",          "target_include_directories", "target_compile_definitions",
    "target_compile_options",  "target_compile_features",    "target_precompile_headers",
    "target_link_libraries",
};

// The commands whose calls open a block, with the command that closes it.
constexpr std::array<std::pair<std::string_view, std::string_view>, 5> Blocks = {{
    {"if", "endif"},
    {"foreach", "endforeach"},
    {"while", "endwhile"},
    {"function", "endfunction"},
    {"macro", "endmacro"},
}};

// Whether `call` is `add_library(<alias> ALIAS <target>)` or `add_executable(...)`.
bool is_alias_call(const CommandCall& call) {
    return (call.name == "add_library" || call.name == "add_executable") && call.arguments.size() == 3 &&
           call.arguments[1].value == "ALIAS";
}

// Whether `value` is written with a variable, a generator expression or a `@` reference.
bool is_written_with_reference(std::string_view value) {
    return value.contains("${") || value.contains("$<") || value.contains('@');
}

// The place of a call in the written order: the `add_*` call first, then the alias calls, an
// unknown command (a chain block) last; the blank and comment lines above a call do not count.
std::size_t call_rank(std::string_view call) {
    const auto name = call_command(call);
    if (name.starts_with("add_")) {
        const auto commands = parse_commands(call);
        return !commands.empty() && is_alias_call(commands.front()) ? 1 : 0;
    }
    return static_cast<std::size_t>(std::ranges::find(CallOrder, name) - CallOrder.begin()) + 2;
}

// The new block depth after `call`, from `depth`.
int block_depth(const CommandCall& call, int depth) {
    for (const auto& [open, close] : Blocks) {
        if (call.name == open) {
            return depth + 1;
        }
        if (call.name == close) {
            return std::max(depth - 1, 0);
        }
    }
    return depth;
}

// The first lines of the unlocked alias calls, in `text`, of the target defined on `add_line`:
// not in a block and written with no reference.
std::vector<int> unlocked_alias_lines(std::string_view text, int add_line) {
    const auto commands = parse_commands(text);
    const auto add = std::ranges::find(commands, add_line, &CommandCall::line);
    if (add == commands.end() || add->arguments.empty() ||
        is_written_with_reference(add->arguments.front().value)) {
        return {};
    }
    const auto& target = add->arguments.front().value;
    std::vector<int> lines;
    int depth = 0;
    for (const auto& call : commands) {
        if (depth == 0 && is_alias_call(call) && call.arguments[2].value == target &&
            !is_written_with_reference(call.arguments[0].value)) {
            lines.push_back(call.line);
        }
        depth = block_depth(call, depth);
    }
    return lines;
}

// `calls` in the written order.
std::vector<std::string> ordered(std::vector<std::string> calls) {
    std::ranges::stable_sort(calls, {}, [](const std::string& call) { return call_rank(call); });
    return calls;
}

// The lines of `text`, without their `\n`.
std::vector<std::string_view> split_lines(std::string_view text) {
    std::vector<std::string_view> lines;
    while (!text.empty()) {
        const auto end = text.find('\n');
        lines.push_back(text.substr(0, end));
        text = end == std::string_view::npos ? std::string_view{} : text.substr(end + 1);
    }
    return lines;
}

// The 1-based lines covered by the calls that start on `first_lines`.
std::set<int> covered_lines(std::string_view text, const std::vector<int>& first_lines) {
    std::set<int> lines;
    for (const int first : first_lines) {
        const int last = call_last_line(text, first).value_or(first - 1);
        for (int line = first; line <= last; ++line) {
            lines.insert(line);
        }
    }
    return lines;
}

bool is_blank(std::string_view line) { return line.find_first_not_of(" \t\r") == std::string_view::npos; }

// The 1-based lines covered by the calls, the unlocked alias calls and the chains of a target.
std::set<int> removed_lines(std::string_view text, const TargetCallLines& lines) {
    auto first_lines = lines.call_lines;
    first_lines.push_back(lines.add_line);
    std::ranges::copy(unlocked_alias_lines(text, lines.add_line), std::back_inserter(first_lines));
    auto removed = covered_lines(text, first_lines);
    for (const auto& range : lines.chain_ranges) {
        for (int line = range.first_line; line <= range.last_line; ++line) {
            removed.insert(line);
        }
    }
    return removed;
}

// The number of blank lines at the end of `lines`.
std::size_t trailing_blank_count(const std::vector<std::string_view>& lines) {
    const auto last = std::ranges::find_if_not(lines.rbegin(), lines.rend(), is_blank);
    return static_cast<std::size_t>(last - lines.rbegin());
}

// `result` without the blank lines at its end that `text` does not have at its end, so that a removed call
// leaves no blank line at the end of the file.
std::string without_new_trailing_blank_lines(const std::string& result, std::string_view text) {
    auto lines = split_lines(result);
    const auto kept = std::min(trailing_blank_count(lines), trailing_blank_count(split_lines(text)));
    lines.resize(lines.size() - trailing_blank_count(lines) + kept);
    std::string trimmed;
    for (const auto line : lines) {
        trimmed.append(line).append("\n");
    }
    return trimmed;
}

std::string join_lines(const std::vector<std::string>& lines) {
    std::string text;
    for (const auto& line : lines) {
        text += line;
        text += '\n';
    }
    return text;
}

}  // namespace

std::string rewrite_target(std::string_view text, const TargetCallLines& lines,
                           const std::vector<std::string>& new_calls, const std::vector<PlacedBlock>& placed) {
    std::vector<int> placed_lines;
    std::ranges::transform(placed, std::back_inserter(placed_lines), &PlacedBlock::line);
    const auto removed = rewritten_lines(text, lines, !new_calls.empty(), placed_lines);
    const auto inserted = join_lines(ordered(new_calls));
    const auto text_lines = split_lines(text);
    std::string result;
    for (int line = 1; line <= static_cast<int>(text_lines.size()); ++line) {
        if (line == lines.add_line) {
            result += inserted;
        }
        for (const auto& block : placed | std::views::filter([&](const PlacedBlock& at) { return at.line == line; })) {
            result.append(block.text).append("\n");
        }
        if (!removed.contains(line)) {
            result.append(text_lines[line - 1]).append("\n");
        }
    }
    result = without_new_trailing_blank_lines(result, text);
    if (!text.ends_with('\n') && result.ends_with('\n')) {
        result.pop_back();
    }
    return result;
}

std::string_view call_command(std::string_view call) {
    while (call.starts_with('\n') || call.starts_with('#')) {
        const auto end = call.find('\n');
        call = end == std::string_view::npos ? std::string_view{} : call.substr(end + 1);
    }
    return call.substr(0, call.find('('));
}

std::set<int> rewritten_lines(std::string_view text, const TargetCallLines& lines, bool inserting,
                              const std::vector<int>& placed_lines) {
    const auto removed = removed_lines(text, lines);
    const auto text_lines = split_lines(text);
    auto rewritten = removed;
    bool after_blank = false; // whether the line written last is blank
    for (int line = 1; line <= static_cast<int>(text_lines.size()); ++line) {
        if ((line == lines.add_line && inserting) || std::ranges::contains(placed_lines, line)) {
            after_blank = false;
        }
        if (removed.contains(line)) {
            continue;
        }
        const bool blank = is_blank(text_lines[line - 1]);
        if (blank && after_blank && removed.contains(line - 1)) {
            rewritten.insert(line);
        } else {
            after_blank = blank;
        }
    }
    return rewritten;
}

std::string append_calls(std::string_view text, const std::vector<std::string>& calls) {
    std::string result{text};
    if (!result.empty()) {
        result += result.ends_with('\n') ? "\n" : "\n\n";
    }
    return result + join_lines(calls);
}

std::string append_subdirectory(std::string_view text, std::string_view name) {
    const auto commands = parse_commands(text);
    const bool present = std::ranges::any_of(commands, [&](const CommandCall& call) {
        return call.name == "add_subdirectory" && !call.arguments.empty() &&
               call.arguments.front().value == name;
    });
    return present ? std::string{text}
                   : append_calls(text, {"add_subdirectory(" + std::string{name} + ")"});
}

}  // namespace agentic_cmake::cmake
