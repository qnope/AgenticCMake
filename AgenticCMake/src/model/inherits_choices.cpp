#include "model/inherits_choices.h"

#include <algorithm>

#include "model/presets_list_model.h"

namespace agentic_cmake::model {

namespace {

using presets::Json;

// The parents named by the `inherits` of `preset`: a string or a list of strings.
std::vector<std::string> parents_of(const presets::Preset& preset) {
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

// `name` and the presets of `kind_presets` that inherit from it, directly or not.
std::vector<std::string> preset_and_descendants(const std::vector<presets::Preset>& kind_presets,
                                                const std::string& name) {
    std::vector<std::string> found{name};
    bool grown = true;
    while (grown) {
        grown = false;
        for (const auto& preset : kind_presets) {
            const bool inherits_found = std::ranges::any_of(
                parents_of(preset), [&](const std::string& parent) { return std::ranges::contains(found, parent); });
            if (inherits_found && !std::ranges::contains(found, preset.name)) {
                found.push_back(preset.name);
                grown = true;
            }
        }
    }
    return found;
}

}  // namespace

std::vector<std::string> offered_parents(const std::vector<PresetEntry>& entries, presets::PresetKind kind,
                                         const std::string& name) {
    std::vector<presets::Preset> kind_presets;
    for (const auto& entry : entries) {
        if (entry.kind == kind) {
            kind_presets.push_back(entry.preset);
        }
    }
    const auto excluded = preset_and_descendants(kind_presets, name);
    std::vector<std::string> offered;
    for (const auto& preset : kind_presets) {
        if (!std::ranges::contains(excluded, preset.name)) {
            offered.push_back(preset.name);
        }
    }
    return offered;
}

std::vector<InheritsItem> inherits_items(const std::vector<std::string>& parents,
                                         const std::vector<std::string>& offered) {
    std::vector<InheritsItem> items;
    for (const auto& parent : parents) {
        if (!std::ranges::contains(offered, parent)) {
            items.push_back({.name = parent, .checked = true});
        }
    }
    for (const auto& preset : offered) {
        items.push_back({.name = preset, .checked = std::ranges::contains(parents, preset)});
    }
    return items;
}

std::vector<std::string> clicked_parents(std::vector<std::string> parents, const std::string& clicked) {
    if (std::erase(parents, clicked) == 0) {
        parents.push_back(clicked);
    }
    return parents;
}

std::optional<presets::Json> inherits_value(const std::vector<std::string>& parents) {
    if (parents.empty()) {
        return std::nullopt;
    }
    if (parents.size() == 1) {
        return Json(parents.front());
    }
    return Json(parents);
}

}  // namespace agentic_cmake::model
