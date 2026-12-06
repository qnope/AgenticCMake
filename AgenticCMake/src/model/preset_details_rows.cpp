#include "model/preset_details_rows.h"

#include <algorithm>
#include <ranges>
#include <span>
#include <string_view>
#include <utility>

#include "presets/preset_inheritance.h"

namespace agentic_cmake::model {

namespace {

using presets::Json;
using presets::PresetKind;
using presets::ResolvedPreset;
using presets::ResolvedValues;

struct FieldSpec {
    std::string_view label;
    std::vector<std::string> path;
    DetailEditor editor;
};

std::vector<FieldSpec> kind_fields(PresetKind kind) {
    using enum DetailEditor;
    switch (kind) {
    case PresetKind::Configure:
        return {{"generator", {"generator"}, Text},         {"binaryDir", {"binaryDir"}, Text},
                {"toolchainFile", {"toolchainFile"}, Text}, {"architecture", {"architecture"}, Text},
                {"toolset", {"toolset"}, Text}};
    case PresetKind::Build:
        return {{"configurePreset", {"configurePreset"}, Choice}, {"configuration", {"configuration"}, Text},
                {"targets", {"targets"}, List},                   {"jobs", {"jobs"}, Integer},
                {"cleanFirst", {"cleanFirst"}, Check}};
    case PresetKind::Test:
        return {{"configurePreset", {"configurePreset"}, Choice},
                {"configuration", {"configuration"}, Text},
                {"filter.include.name", {"filter", "include", "name"}, Text},
                {"filter.exclude.name", {"filter", "exclude", "name"}, Text},
                {"output.outputOnFailure", {"output", "outputOnFailure"}, Check},
                {"execution.jobs", {"execution", "jobs"}, Integer}};
    case PresetKind::Package:
        return {{"configurePreset", {"configurePreset"}, Choice},
                {"configurations", {"configurations"}, List},
                {"generators", {"generators"}, List}};
    case PresetKind::Workflow:
        return {};
    }
    return {};
}

// The value at `path` of the resolved values, with the preset that gives it.
void set_value(PresetDetailsNode& row, const ResolvedValues& values, const std::string& preset) {
    const auto found = values.find(row.path.front());
    if (!found) {
        return;
    }
    const Json* value = &found->value;
    for (const auto& key : std::span{row.path}.subspan(1)) {
        if (!value->is_object() || !value->contains(key)) {
            return;
        }
        value = &(*value)[key];
    }
    row.value = *value;
    row.origin = found->origin;
    row.inherited = found->origin != preset;
}

void add_field(PresetDetailsNode& root, const FieldSpec& spec, const ResolvedValues& values,
               const std::string& preset) {
    auto& row = root.add(std::string{spec.label});
    row.path = spec.path;
    row.editor = spec.editor;
    set_value(row, values, preset);
}

std::string entry_type(const Json& value) {
    const auto type = value.is_object() ? value.find("type") : value.end();
    return type != value.end() && type->is_string() ? type->get<std::string>() : std::string{};
}

void add_section(PresetDetailsNode& root, const std::string& key, const ResolvedValues& entries,
                 const std::string& preset) {
    const bool cache = key == "cacheVariables";
    auto& section = root.add(key);
    section.kind = cache ? DetailRow::CacheVariables : DetailRow::Field;
    for (const auto& entry : entries.values) {
        auto& row = section.add(entry.key);
        row.path = {key, entry.key};
        row.editor = cache ? DetailEditor::None : DetailEditor::Text;
        row.kind = cache ? DetailRow::CacheVariable : DetailRow::Field;
        row.type = cache ? entry_type(entry.value) : std::string{};
        row.value = entry.value;
        row.origin = entry.origin;
        row.inherited = entry.origin != preset;
    }
}

void add_steps(PresetDetailsNode& root, const ResolvedValues& fields) {
    const auto steps = fields.find("steps");
    if (!steps || !steps->value.is_array()) {
        return;
    }
    for (const Json& step : steps->value) {
        if (step.is_object()) {
            root.add(step.value("type", std::string{}) + ": " + step.value("name", std::string{}));
        }
    }
}

// The preset resolved through its parents; its own values only when that fails, nothing when it is unknown.
ResolvedPreset resolved(const std::vector<presets::Preset>& kind_presets, const std::string& name) {
    if (auto preset = presets::resolve_preset(kind_presets, name)) {
        return *std::move(preset);
    }
    const auto own = std::ranges::find(kind_presets, name, &presets::Preset::name);
    if (own == kind_presets.end()) {
        return {};
    }
    auto alone = *own;
    alone.fields.erase("inherits");
    return presets::resolve_preset({alone}, name).value_or(ResolvedPreset{});
}

}  // namespace

PresetDetailsNode::PresetDetailsNode(std::string node_label, PresetDetailsNode* parent_node)
    : label(std::move(node_label)), owner(parent_node) {}

PresetDetailsNode& PresetDetailsNode::add(std::string node_label) {
    return *nodes.emplace_back(std::make_unique<PresetDetailsNode>(std::move(node_label), this));
}

std::unique_ptr<PresetDetailsNode> preset_details_rows(const std::vector<presets::Preset>& kind_presets,
                                                        PresetKind kind, const std::string& name) {
    auto root = std::make_unique<PresetDetailsNode>(std::string{}, nullptr);
    const auto preset = resolved(kind_presets, name);
    add_field(*root, {"name", {"name"}, DetailEditor::None}, preset.fields, name);
    add_field(*root, {"displayName", {"displayName"}, DetailEditor::Text}, preset.fields, name);
    if (kind == PresetKind::Workflow) {
        add_steps(*root, preset.fields);
        return root;
    }
    add_field(*root, {"hidden", {"hidden"}, DetailEditor::Check}, preset.fields, name);
    add_field(*root, {"inherits", {"inherits"}, DetailEditor::Inherits}, preset.fields, name);
    add_section(*root, "environment", preset.environment, name);
    add_field(*root, {"condition", {"condition"}, DetailEditor::None}, preset.fields, name);
    for (const auto& spec : kind_fields(kind)) {
        add_field(*root, spec, preset.fields, name);
    }
    if (kind == PresetKind::Configure) {
        add_section(*root, "cacheVariables", preset.cache_variables, name);
    }
    return root;
}

std::string details_value_text(const Json& value) {
    if (value.is_string()) {
        return value.get<std::string>();
    }
    if (value.is_null()) {
        return {};
    }
    if (value.is_array()) {
        std::string text;
        for (const auto& [position, item] : std::views::enumerate(value)) {
            text += (position == 0 ? "" : ";") + details_value_text(item);
        }
        return text;
    }
    if (value.is_object() && value.contains("value")) {
        return details_value_text(value["value"]);
    }
    return value.dump();
}

std::string cache_value_text(const Json& value) {
    if (value.is_boolean()) {
        return value.get<bool>() ? "TRUE" : "FALSE";
    }
    if (value.is_object() && value.contains("value")) {
        return cache_value_text(value["value"]);
    }
    return details_value_text(value);
}

std::vector<CacheVariableMenuItem> cache_variable_menu(const PresetDetailsNode& row, bool included, bool read_only) {
    using enum CacheVariableAction;
    if (included || read_only) {
        return {};
    }
    switch (row.kind) {
    case DetailRow::CacheVariables:
        return {{Add}};
    case DetailRow::CacheVariable:
        return {{Add}, {Edit}, {Remove, !row.inherited}};
    case DetailRow::Field:
        break;
    }
    return {};
}

}  // namespace agentic_cmake::model
