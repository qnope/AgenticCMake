#include "loader/static_options.h"

#include <algorithm>
#include <array>
#include <cctype>

namespace agentic_cmake::loader {
namespace {

bool has_variable(const cmake::Argument& argument) {
    return argument.kind != cmake::ArgumentKind::Bracket && argument.value.contains("${");
}

// Whether `value` is a true constant of CMake: ON, YES, TRUE, Y or a non-zero number.
bool is_on(std::string value) {
    std::ranges::transform(value, value.begin(), [](unsigned char c) { return std::toupper(c); });
    constexpr std::array<std::string_view, 4> TrueConstants{"ON", "YES", "TRUE", "Y"};
    if (std::ranges::contains(TrueConstants, value)) {
        return true;
    }
    return !value.empty() && std::ranges::all_of(value, [](unsigned char c) { return std::isdigit(c); }) &&
           std::ranges::any_of(value, [](char c) { return c != '0'; });
}

bool is_option_call(const cmake::CommandCall& call, std::string_view file, const model::DeclaredOption& option) {
    return call.name == "option" && file == option.file && call.line == option.line;
}

bool is_recognized_condition(const cmake::CommandCall& call, const cmake::OptionNames& declared_options) {
    return (call.name == "if" || call.name == "elseif") &&
           cmake::parse_block_condition(call.arguments, declared_options).has_value();
}

bool names_option(const cmake::CommandCall& call, std::string_view name) {
    const auto tests_names = call.name == "if" || call.name == "elseif" || call.name == "while";
    const auto reference = "${" + std::string{name} + "}";
    return std::ranges::any_of(call.arguments, [&](const cmake::Argument& argument) {
        return (tests_names && argument.kind == cmake::ArgumentKind::Unquoted && argument.value == name) ||
               (argument.kind != cmake::ArgumentKind::Bracket && argument.value.contains(reference));
    });
}

}  // namespace

std::optional<model::DeclaredOption> declared_option(const cmake::CommandCall& call, const Values& values,
                                                     std::string_view file, bool in_block) {
    if (values.items.empty() || values.unknown.front()) {
        return std::nullopt;
    }
    const auto written_with_variable =
        has_variable(call.arguments.front()) || (call.arguments.size() > 1 && has_variable(call.arguments[1]));
    return model::DeclaredOption{.name = values.items[0],
                                 .help = values.items.size() > 1 ? values.items[1] : "",
                                 .default_on = values.items.size() > 2 && is_on(values.items[2]),
                                 .file = std::string{file},
                                 .line = call.line,
                                 .editable = !in_block && !written_with_variable};
}

std::optional<cmake::BlockCondition> subdirectory_block_condition(const Calls& calls, const IfBranches& branches,
                                                                  const cmake::OptionNames& declared_options) {
    if (branches.heads.size() != 1 || branches.endif != branches.heads.front() + 2 || branches.endif >= calls.size() ||
        calls[branches.heads.front() + 1].name != "add_subdirectory") {
        return std::nullopt;
    }
    return cmake::parse_block_condition(calls[branches.heads.front()].arguments, declared_options);
}

std::vector<OptionUse> locked_option_uses(std::span<const ListFile> files, const model::DeclaredOption& option,
                                          const cmake::OptionNames& declared_options) {
    std::vector<OptionUse> uses;
    for (const auto& file : files) {
        for (const auto& call : cmake::parse_commands(file.text)) {
            if (!is_option_call(call, file.path, option) && !is_recognized_condition(call, declared_options) &&
                names_option(call, option.name)) {
                uses.push_back({.file = file.path, .line = call.line});
            }
        }
    }
    return uses;
}

}  // namespace agentic_cmake::loader
