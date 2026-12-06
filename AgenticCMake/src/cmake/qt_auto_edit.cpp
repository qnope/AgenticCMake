#include "cmake/qt_auto_edit.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <ranges>
#include <set>
#include <string_view>
#include <utility>
#include <vector>

#include "cmake/call_lines.h"
#include "cmake/command_parser.h"
#include "cmake/target_rewrite.h"

namespace agentic_cmake::cmake {

namespace {

bool has_variable(const Argument& argument) {
    return argument.kind != ArgumentKind::Bracket &&
           (argument.value.contains("${") || argument.value.contains("$<") || argument.value.contains('@'));
}

bool is_unlocked(const LocatedCall& located) {
    return located.unconditional && std::ranges::none_of(located.call.arguments, has_variable);
}

bool first_argument_is(const CommandCall& call, std::string_view value) {
    return !call.arguments.empty() && call.arguments.front().value == value;
}

// A `set_target_properties(<targets>... PROPERTIES <name> <value>...)` call.
struct PropertiesCall {
    std::vector<Argument> targets;
    std::vector<Argument> pairs;

    [[nodiscard]] bool names(std::string_view target) const {
        return std::ranges::contains(targets, target, &Argument::value);
    }
    [[nodiscard]] bool names_only(std::string_view target) const { return targets.size() == 1 && names(target); }

    // The index of the name of the pair `property`, if any.
    [[nodiscard]] std::optional<std::size_t> pair_of(std::string_view property) const {
        for (std::size_t index = 0; index + 1 < pairs.size(); index += 2) {
            if (pairs[index].value == property) {
                return index;
            }
        }
        return std::nullopt;
    }

    [[nodiscard]] std::string text(bool multi_line) const {
        std::string result = "set_target_properties(" + joined(targets) + " PROPERTIES";
        for (std::size_t index = 0; index + 1 < pairs.size(); index += 2) {
            result += (multi_line ? "\n    " : " ") + argument_text(pairs[index]) + " " +
                      argument_text(pairs[index + 1]);
        }
        return result + ")";
    }
};

std::optional<PropertiesCall> properties_call(const LocatedCall& located) {
    const auto& arguments = located.call.arguments;
    const auto keyword = std::ranges::find(arguments, std::string_view{"PROPERTIES"}, &Argument::value);
    if (located.call.name != "set_target_properties" || !is_unlocked(located) || keyword == arguments.end()) {
        return std::nullopt;
    }
    return PropertiesCall{.targets = {arguments.begin(), keyword}, .pairs = {std::next(keyword), arguments.end()}};
}

// Replaces the lines of `located` by `call` written again, on several lines when it spanned several.
void rewrite_call(Lines& lines, const LocatedCall& located, const PropertiesCall& call) {
    lines.replace(located.call.line, located.last_line, call.text(located.last_line > located.call.line));
}

// Removes `property` from a set_target_properties call that names `target`; true when the call changed.
bool remove_from_properties_call(Lines& lines, const LocatedCall& located, std::string_view target,
                                 std::string_view property) {
    auto call = properties_call(located);
    if (!call || !call->names(target)) {
        return false;
    }
    const auto pair = call->pair_of(property);
    if (!pair) {
        return false;
    }
    const auto at = call->pairs.begin() + static_cast<std::ptrdiff_t>(*pair);
    call->pairs.erase(at, at + 2);
    if (call->pairs.empty()) {
        lines.replace(located.call.line, located.last_line, std::nullopt);
    } else {
        rewrite_call(lines, located, *call);
    }
    return true;
}

// Takes `target` out of a set_property(TARGET ... PROPERTY <property> ...) call, removed when no target is left.
void remove_from_set_property(Lines& lines, const LocatedCall& located, std::string_view target,
                              std::string_view property) {
    auto arguments = located.call.arguments;
    const auto keyword = std::ranges::find(arguments, std::string_view{"PROPERTY"}, &Argument::value);
    if (located.call.name != "set_property" || !is_unlocked(located) || !first_argument_is(located.call, "TARGET") ||
        keyword == arguments.end() || std::next(keyword) == arguments.end() || std::next(keyword)->value != property ||
        std::ranges::contains(arguments, std::string_view{"APPEND"}, &Argument::value) ||
        std::ranges::contains(arguments, std::string_view{"APPEND_STRING"}, &Argument::value)) {
        return;
    }
    const auto named = std::ranges::find(arguments.begin() + 1, keyword, target, &Argument::value);
    if (named == keyword) {
        return;
    }
    const bool last_target = std::distance(arguments.begin(), keyword) == 2;
    arguments.erase(named);
    lines.replace(located.call.line, located.last_line,
                  last_target ? std::nullopt : std::optional{"set_property(" + joined(arguments) + ")"});
}

// The last line of the add_* call of `target` and of the target_*(<target> ...) calls right after it.
std::optional<int> definition_last_line(const std::vector<LocatedCall>& calls, std::string_view target) {
    static const std::set<std::string, std::less<>> AddCommands{
        "add_executable", "add_library", "qt_add_executable", "qt6_add_executable", "qt_add_library",
        "qt6_add_library"};
    auto found = std::ranges::find_if(calls, [&](const LocatedCall& located) {
        return AddCommands.contains(located.call.name) && first_argument_is(located.call, target);
    });
    if (found == calls.end()) {
        return std::nullopt;
    }
    int last = found->last_line;
    for (++found; found != calls.end() && found->call.name.starts_with("target_") &&
                  first_argument_is(found->call, target);
         ++found) {
        last = found->last_line;
    }
    return last;
}

// Adds the pair to the first unlocked set_target_properties call of `target` alone, else writes a new call.
std::string add_property(std::string_view text, std::string_view target, std::string_view property,
                         std::string_view value) {
    const auto calls = located_calls(text);
    Lines lines{text};
    for (const auto& located : calls) {
        if (auto call = properties_call(located); call && call->names_only(target)) {
            call->pairs.push_back(unquoted(property));
            call->pairs.push_back(unquoted(value));
            rewrite_call(lines, located, *call);
            return lines.text();
        }
    }
    const PropertiesCall call{.targets = {unquoted(target)}, .pairs = {unquoted(property), unquoted(value)}};
    const auto after = definition_last_line(calls, target);
    if (!after) {
        return append_calls(text, {call.text(false)});
    }
    lines.insert_after(*after, call.text(false) + "\n");
    return lines.text();
}

}  // namespace

std::string set_target_property(std::string_view text, std::string_view target, std::string_view property,
                                std::string_view value) {
    Lines lines{text};
    for (const auto& located : located_calls(text)) {
        auto call = properties_call(located);
        const auto pair = call && call->names_only(target) ? call->pair_of(property) : std::nullopt;
        if (pair) {
            call->pairs[*pair + 1] = unquoted(value);
            rewrite_call(lines, located, *call);
            return lines.text();
        }
    }
    return add_property(remove_target_property(text, target, property), target, property, value);
}

// The calls are edited from the last one, so that the lines of the calls before it do not move.
std::string remove_target_property(std::string_view text, std::string_view target, std::string_view property) {
    Lines lines{text};
    for (const auto& located : located_calls(text) | std::views::reverse) {
        if (!remove_from_properties_call(lines, located, target, property)) {
            remove_from_set_property(lines, located, target, property);
        }
    }
    return lines.text();
}

std::string set_variable_on(std::string_view text, std::string_view variable) {
    int after = 0;
    for (const auto& located : located_calls(text)) {
        if (located.unconditional && located.call.name == "project") {
            after = located.last_line;
        }
    }
    Lines lines{text};
    lines.insert_after(after, "set(" + std::string{variable} + " ON)\n");
    return lines.text();
}

std::string remove_variable(std::string_view text, std::string_view variable) {
    Lines lines{text};
    for (const auto& located : located_calls(text) | std::views::reverse) {
        if (located.unconditional && located.call.name == "set" && first_argument_is(located.call, variable)) {
            lines.replace(located.call.line, located.last_line, std::nullopt);
        }
    }
    return lines.text();
}

}  // namespace agentic_cmake::cmake
