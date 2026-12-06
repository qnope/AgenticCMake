#pragma once

#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "model/fwd_decls.h"
#include "presets/fwd_decls.h"

namespace agentic_cmake::model {

// A checkable item of the inherits combo box: the name of a preset, and whether it is a parent.
struct InheritsItem {
    std::string name;
    bool checked = false;

    bool operator==(const InheritsItem&) const = default;
};

// The presets that the preset `name` of `kind` may inherit, in the order of `entries` (the presets of
// CMakePresets.json, then those of each included file): every preset of `kind`, hidden or included, except
// `name` itself and every preset that inherits from it, directly or not, which would make a cycle.
[[nodiscard]] std::vector<std::string> offered_parents(const std::vector<PresetEntry>& entries,
                                                       presets::PresetKind kind, const std::string& name);

// The items of the combo box: the current `parents` that are not offered first, checked, in their order;
// then each offered preset, checked when it is a parent.
[[nodiscard]] std::vector<InheritsItem> inherits_items(const std::vector<std::string>& parents,
                                                       const std::vector<std::string>& offered);

// The parents after a click on the item `clicked`: a parent leaves, the others keep their order; a preset
// that is not a parent goes last.
[[nodiscard]] std::vector<std::string> clicked_parents(std::vector<std::string> parents, const std::string& clicked);

// The value of `inherits` to write: a string for one parent, a list for several, none (the field is
// removed) for no parent.
[[nodiscard]] std::optional<presets::Json> inherits_value(const std::vector<std::string>& parents);

}  // namespace agentic_cmake::model
