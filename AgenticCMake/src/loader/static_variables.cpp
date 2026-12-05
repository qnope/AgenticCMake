#include "loader/static_variables.h"

#include <algorithm>
#include <cctype>
#include <iterator>
#include <string_view>
#include <utility>

namespace agentic_cmake::loader {
namespace {

// Bounds the expansions of the innermost references of one argument, so that a value holding `${`
// cannot loop forever.
constexpr int MaxExpansions = 100;

bool is_name_char(char character) {
    return std::isalnum(static_cast<unsigned char>(character)) != 0 || std::string_view{"_./+-"}.contains(character);
}

// The position of the next `${NAME}` of `text` from `from` that holds no other reference, or npos.
std::size_t innermost_reference(std::string_view text, std::size_t from) {
    for (auto begin = text.find("${", from); begin != std::string_view::npos; begin = text.find("${", begin + 2)) {
        auto end = begin + 2;
        while (end < text.size() && is_name_char(text[end])) {
            ++end;
        }
        if (end < text.size() && text[end] == '}') {
            return begin;
        }
    }
    return std::string_view::npos;
}

// Whether `text` references a variable of unknown value, nested references expanded from the inside out.
bool references_unknown(std::string text, const Scope& scope, const cmake::VariableNames& set_names) {
    std::size_t from = 0;
    for (int expansion = 0; expansion < MaxExpansions; ++expansion) {
        const auto begin = innermost_reference(text, from);
        if (begin == std::string::npos) {
            return false;
        }
        const auto end = text.find('}', begin);
        const auto name = text.substr(begin + 2, end - begin - 2);
        if (is_unknown(name, scope, set_names)) {
            return true;
        }
        const auto found = scope.variables.find(name);
        const auto value = found == scope.variables.end() ? std::string{} : found->second;
        text.replace(begin, end - begin + 1, value);
        from = value.contains("${") ? begin + value.size() : begin;
    }
    return true;
}

}  // namespace

void make_unknown(Scope& scope, const std::string& name) {
    scope.variables.erase(name);
    scope.normal_names.erase(name);
    scope.undefined_names.erase(name);
    scope.unknown_names.insert(name);
}

void assign_normal(Scope& scope, const std::string& name, std::string value) {
    scope.normal_names.insert(name);
    scope.unknown_names.erase(name);
    scope.variables.insert_or_assign(name, std::move(value));
}

void unset_normal(Scope& scope, const std::string& name) {
    scope.normal_names.erase(name);
    const auto entry = scope.cache.find(name);
    if (entry != scope.cache.end() && !entry->second) {
        scope.variables.erase(name);
        scope.unknown_names.insert(name);
        return;
    }
    scope.unknown_names.erase(name);
    if (entry == scope.cache.end()) {
        scope.variables.erase(name);
    } else {
        scope.variables.insert_or_assign(name, *entry->second);
    }
}

void assign_normal_or_unknown(Scope& scope, const std::string& name, std::optional<std::string> value) {
    if (value) {
        assign_normal(scope, name, std::move(*value));
    } else {
        make_unknown(scope, name);
        scope.normal_names.insert(name);
    }
}

void assign_parent(Scope& scope, const std::string& name, std::optional<std::string> value) {
    if (value) {
        scope.parent_unknown_names.erase(name);
        scope.parent_values.insert_or_assign(name, std::move(value));
    } else {
        scope.parent_values.erase(name);
        scope.parent_unknown_names.insert(name);
    }
}

void unset_parent(Scope& scope, const std::string& name) {
    scope.parent_unknown_names.erase(name);
    scope.parent_values.insert_or_assign(name, std::nullopt);
}

std::string join_list(std::span<const std::string> items) {
    std::string text;
    for (std::size_t index = 0; index < items.size(); ++index) {
        text += (index == 0 ? "" : ";") + items[index];
    }
    return text;
}

std::optional<std::string> Values::known_join(std::size_t from, std::size_t to) const {
    if (std::any_of(unknown.begin() + static_cast<std::ptrdiff_t>(from),
                    unknown.begin() + static_cast<std::ptrdiff_t>(to), std::identity{})) {
        return std::nullopt;
    }
    return written_join(from, to);
}

std::string Values::written_join(std::size_t from, std::size_t to) const {
    return join_list(std::span{items}.subspan(from, to - from));
}

bool is_unknown(const std::string& name, const Scope& scope, const cmake::VariableNames& set_names) {
    if (scope.variables.contains(name)) {
        return false;
    }
    return scope.unknown_names.contains(name) ||
           (!scope.undefined_names.contains(name) && !set_names.contains(name));
}

Values expand_values(const std::vector<cmake::Argument>& arguments, const Scope& scope,
                     const cmake::VariableNames& set_names) {
    Values values;
    for (const auto& argument : arguments) {
        if (argument.kind != cmake::ArgumentKind::Bracket && references_unknown(argument.value, scope, set_names)) {
            values.items.push_back(argument.value);
            values.unknown.push_back(true);
            continue;
        }
        for (auto& item : cmake::expand_arguments({argument}, scope.variables)) {
            values.items.push_back(std::move(item));
            values.unknown.push_back(false);
        }
    }
    return values;
}

std::vector<std::string> expand_as_written(std::span<const cmake::Argument> arguments, const Scope& scope,
                                           const cmake::VariableNames& set_names) {
    std::vector<std::string> items;
    for (const auto& argument : arguments) {
        auto expanded = expand_values({argument}, scope, set_names).items;
        if (std::ranges::any_of(expanded, [](const auto& item) { return item.contains(SourceRootPlaceholder); })) {
            items.push_back(argument.value);
        } else {
            items.insert(items.end(), std::make_move_iterator(expanded.begin()),
                         std::make_move_iterator(expanded.end()));
        }
    }
    return items;
}

}  // namespace agentic_cmake::loader
