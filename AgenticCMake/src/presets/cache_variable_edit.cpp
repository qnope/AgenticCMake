#include "presets/cache_variable_edit.h"

#include "presets/presets_file.h"

#include <algorithm>
#include <expected>
#include <format>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace agentic_cmake::presets {

namespace {

constexpr std::string_view CacheVariablesKey = "cacheVariables";

using OwnVariables = std::expected<Json, std::string>;

// The own "cacheVariables" of the configure preset `preset` (an empty object
// when it has none), or a message when the text or the preset is not found.
OwnVariables own_variables(std::string_view text, std::string_view preset) {
    auto file = read_presets_file(text);
    if (!file) {
        return std::unexpected{std::move(file.error())};
    }
    const auto& configure = file->of(PresetKind::Configure);
    const auto found = std::ranges::find(configure, preset, &Preset::name);
    if (found == configure.end()) {
        return std::unexpected{std::format(R"(in CMakePresets.json, "{}" has no preset named "{}")",
                                           kind_key(PresetKind::Configure), preset)};
    }
    const auto variables = found->fields.find(CacheVariablesKey);
    return variables != found->fields.end() && variables->is_object() ? *variables : Json::object();
}

Json entry_of(const CacheVariable& variable) {
    if (!variable.type) {
        return Json(variable.value);
    }
    return Json{{"type", *variable.type}, {"value", variable.value}};
}

std::string not_own_message(std::string_view preset, std::string_view name) {
    return std::format(R"(the preset "{}" has no cache variable "{}" of its own)", preset, name);
}

// `variables` with the entry `old_name` replaced, at its position, by `variable`.
OwnVariables renamed(const Json& variables, const CacheVariableChange& change) {
    const std::string& name = change.variable.name;
    if (!variables.contains(change.old_name)) {
        return std::unexpected{not_own_message(change.preset, change.old_name)};
    }
    if (variables.contains(name)) {
        return std::unexpected{
            std::format(R"(the preset "{}" already has a cache variable "{}")", change.preset, name)};
    }
    Json result = Json::object();
    for (const auto& [key, value] : variables.items()) {
        if (key == change.old_name) {
            result[name] = entry_of(change.variable);
        } else {
            result[key] = value;
        }
    }
    return result;
}

OwnVariables changed(Json variables, const CacheVariableChange& change) {
    if (!change.old_name.empty() && change.old_name != change.variable.name) {
        return renamed(variables, change);
    }
    variables[change.variable.name] = entry_of(change.variable);
    return variables;
}

FieldChange variables_change(std::string_view preset, std::vector<std::string> path, std::optional<Json> value) {
    return FieldChange{
        .kind = PresetKind::Configure, .preset = std::string{preset}, .path = std::move(path), .value = std::move(value)};
}

} // namespace

EditResult set_cache_variable(std::string_view text, const CacheVariableChange& change) {
    if (change.variable.name.empty()) {
        return std::unexpected{std::string{"a cache variable needs a name"}};
    }
    auto variables = own_variables(text, change.preset).and_then(
        [&change](Json own) { return changed(std::move(own), change); });
    if (!variables) {
        return std::unexpected{std::move(variables.error())};
    }
    return apply_field_change(
        text, variables_change(change.preset, {std::string{CacheVariablesKey}}, std::move(*variables)));
}

EditResult remove_cache_variable(std::string_view text, std::string_view preset, std::string_view name) {
    const auto variables = own_variables(text, preset);
    if (!variables) {
        return std::unexpected{variables.error()};
    }
    if (!variables->contains(name)) {
        return std::unexpected{not_own_message(preset, name)};
    }
    return apply_field_change(
        text, variables_change(preset, {std::string{CacheVariablesKey}, std::string{name}}, std::nullopt));
}

} // namespace agentic_cmake::presets
