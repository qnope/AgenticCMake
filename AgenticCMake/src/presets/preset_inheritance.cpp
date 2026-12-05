#include "presets/preset_inheritance.h"
#include "presets/presets_file.h"

#include <algorithm>
#include <array>
#include <format>
#include <utility>

namespace agentic_cmake::presets {

namespace {

using ResolveResult = std::expected<ResolvedPreset, std::string>;

// The fields that CMake never inherits from a parent.
constexpr std::array<std::string_view, 5> NotInheritedFields{"name", "hidden", "inherits", "displayName",
                                                             "description"};

bool is_inherited(std::string_view key) {
    return std::ranges::find(NotInheritedFields, key) == NotInheritedFields.end();
}

void add_if_missing(ResolvedValues& values, const ResolvedValue& value) {
    if (!values.find(value.key)) {
        values.values.push_back(value);
    }
}

ResolvedValues entries_of(const Json& object, const std::string& origin) {
    ResolvedValues entries;
    for (const auto& [key, value] : object.items()) {
        entries.values.push_back(ResolvedValue{.key = key, .value = value, .origin = origin});
    }
    return entries;
}

ResolvedPreset own_values(const Preset& preset) {
    ResolvedPreset own;
    for (const auto& [key, value] : preset.fields.items()) {
        if (key == "environment" && value.is_object()) {
            own.environment = entries_of(value, preset.name);
        } else if (key == "cacheVariables" && value.is_object()) {
            own.cache_variables = entries_of(value, preset.name);
        } else {
            own.fields.values.push_back(ResolvedValue{.key = key, .value = value, .origin = preset.name});
        }
    }
    return own;
}

void merge_parent(ResolvedPreset& child, const ResolvedPreset& parent) {
    for (const ResolvedValue& value : parent.fields.values) {
        if (is_inherited(value.key)) {
            add_if_missing(child.fields, value);
        }
    }
    for (const ResolvedValue& entry : parent.environment.values) {
        add_if_missing(child.environment, entry);
    }
    for (const ResolvedValue& entry : parent.cache_variables.values) {
        add_if_missing(child.cache_variables, entry);
    }
}

std::vector<std::string> parents_of(const Preset& preset) {
    const auto inherits = preset.fields.find("inherits");
    if (inherits == preset.fields.end()) {
        return {};
    }
    if (inherits->is_string()) {
        return {inherits->get<std::string>()};
    }
    std::vector<std::string> parents;
    if (inherits->is_array()) {
        for (const Json& parent : *inherits) {
            if (parent.is_string()) {
                parents.push_back(parent.get<std::string>());
            }
        }
    }
    return parents;
}

std::string cycle_message(const std::vector<std::string>& chain, const std::string& name) {
    std::string cycle;
    for (auto link = std::ranges::find(chain, name); link != chain.end(); ++link) {
        cycle += *link + " -> ";
    }
    return std::format("the presets inherit from each other in a cycle: {}{}", cycle, name);
}

// Resolves `preset`, reached through the presets of `chain` (each one
// inheriting from the next), to find the cycles.
ResolveResult resolve(const std::vector<Preset>& presets, const Preset& preset, std::vector<std::string> chain) {
    chain.push_back(preset.name);
    ResolvedPreset resolved = own_values(preset);
    for (const std::string& parent_name : parents_of(preset)) {
        if (std::ranges::contains(chain, parent_name)) {
            return std::unexpected{cycle_message(chain, parent_name)};
        }
        const auto parent = std::ranges::find(presets, parent_name, &Preset::name);
        if (parent == presets.end()) {
            return std::unexpected{
                std::format(R"(the preset "{}" inherits the unknown preset "{}")", preset.name, parent_name)};
        }
        auto parent_values = resolve(presets, *parent, chain);
        if (!parent_values) {
            return parent_values;
        }
        merge_parent(resolved, *parent_values);
    }
    return resolved;
}

} // namespace

std::optional<ResolvedValue> ResolvedValues::find(std::string_view key) const {
    const auto value = std::ranges::find(values, key, &ResolvedValue::key);
    return value != values.end() ? std::optional{*value} : std::nullopt;
}

ResolveResult resolve_preset(const std::vector<Preset>& presets, std::string_view name) {
    const auto preset = std::ranges::find(presets, name, &Preset::name);
    if (preset == presets.end()) {
        return std::unexpected{std::format(R"(there is no preset "{}")", name)};
    }
    return resolve(presets, *preset, {});
}

} // namespace agentic_cmake::presets
