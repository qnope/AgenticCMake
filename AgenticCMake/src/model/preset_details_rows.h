#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "model/fwd_decls.h"
#include "model/tree_node.h"
#include "presets/presets_file.h"

namespace agentic_cmake::model {

// How the value of a details row is edited.
enum class DetailEditor {
    None,     // shown only: name, condition, sections, workflow steps
    Text,     // a string
    Integer,  // a whole number
    Check,    // a checkbox
    List,     // a list, as text separated by ';'
    Choice,   // the name of a configure preset
    Inherits, // the parents of the preset, as a combo box of checkable presets
};

// What a details row holds: a field or an entry, the cacheVariables section, or one cache variable.
enum class DetailRow { Field, CacheVariables, CacheVariable };

// The actions of the context menu of the cache variables.
enum class CacheVariableAction { Add, Edit, Remove };

struct CacheVariableMenuItem {
    CacheVariableAction action;
    bool enabled = true;

    bool operator==(const CacheVariableMenuItem&) const = default;
};

// A row of the details of a preset: a field, a section (environment, cacheVariables) with one child per
// entry, or a workflow step.
struct PresetDetailsNode : NodeBase<PresetDetailsNode> {
    PresetDetailsNode(std::string node_label, PresetDetailsNode* parent_node);

    std::vector<std::unique_ptr<PresetDetailsNode>>& children() { return nodes; }
    const std::vector<std::unique_ptr<PresetDetailsNode>>& children() const { return nodes; }
    PresetDetailsNode* parent() const { return owner; }

    PresetDetailsNode& add(std::string node_label);

    std::string label;
    // The path of the field in the preset object, as presets::FieldChange names it; empty for no field.
    std::vector<std::string> path;
    DetailEditor editor = DetailEditor::None;
    DetailRow kind = DetailRow::Field;
    // The type of a cache variable, empty when it has none.
    std::string type;
    // The value the preset has, own or inherited; none when no preset gives it.
    std::optional<presets::Json> value;
    // The preset that gives the value, and whether it is another one than the preset itself.
    std::string origin;
    bool inherited = false;
    PresetDetailsNode* owner = nullptr;
    std::vector<std::unique_ptr<PresetDetailsNode>> nodes;
};

// The rows of the preset `name` of `kind`, resolved through its `inherits` in `kind_presets` (the presets of
// its kind): the fields of its kind in a fixed order, a child row per entry of environment and cacheVariables
// (a cache variable is named by its name alone, with its type apart, and is edited only through its dialog),
// and for a workflow preset one row "type: name" per step.
// An inheritance that cannot be resolved shows the own values only.
[[nodiscard]] std::unique_ptr<PresetDetailsNode> preset_details_rows(const std::vector<presets::Preset>& kind_presets,
                                                                     presets::PresetKind kind, const std::string& name);

// The text of a value: a string as it is, a list joined with ';', the "value" of an object that has one,
// nothing for null, else the JSON text.
[[nodiscard]] std::string details_value_text(const presets::Json& value);

// The text of the value of a cache variable: TRUE or FALSE for a JSON boolean, else as details_value_text().
[[nodiscard]] std::string cache_value_text(const presets::Json& value);

// The context menu of a details row of a configure preset: "Add" on the cacheVariables row; "Add", "Edit" and
// "Remove" on a cache variable, "Remove" enabled only for an own one; nothing on any other row, for a preset of
// an included file or in read-only mode.
[[nodiscard]] std::vector<CacheVariableMenuItem> cache_variable_menu(const PresetDetailsNode& row, bool included,
                                                                     bool read_only);

}  // namespace agentic_cmake::model
