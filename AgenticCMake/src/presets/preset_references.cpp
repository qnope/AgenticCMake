#include "presets/preset_references.h"

#include "presets/presets_file.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <format>
#include <iterator>
#include <optional>
#include <utility>

namespace agentic_cmake::presets {

namespace {

constexpr int Indent = 2;

using TextResult = std::expected<std::string, std::string>;

// The name of a reference to a preset: what replaces it on a rename, or
// nothing on a delete.
using Replacement = std::optional<std::string_view>;

// The "type" of the workflow steps that name a preset of `kind`, if any.
std::optional<std::string_view> step_type(PresetKind kind) {
    switch (kind) {
    case PresetKind::Configure: return "configure";
    case PresetKind::Build: return "build";
    case PresetKind::Test: return "test";
    case PresetKind::Package: return "package";
    case PresetKind::Workflow: return std::nullopt;
    }
    std::unreachable();
}

bool names(const Json& value, std::string_view name) {
    return value.is_string() && value.get_ref<const std::string&>() == name;
}

bool uses_configure_preset(PresetKind kind) {
    return kind == PresetKind::Build || kind == PresetKind::Test || kind == PresetKind::Package;
}

// Reads the text, checked by read_presets_file, as JSON that keeps key order.
std::expected<Json, std::string> parse(std::string_view text, PresetKind kind, std::string_view name) {
    const auto file = read_presets_file(text);
    if (!file) {
        return std::unexpected{file.error()};
    }
    if (std::ranges::none_of(file->of(kind), [&](const Preset& preset) { return preset.name == name; })) {
        return std::unexpected{std::format(R"(there is no preset "{}" in "{}")", name, kind_key(kind))};
    }
    return Json::parse(text, nullptr, false);
}

// The presets of `kind` in `root`, nothing when the kind is missing.
Json presets_of(const Json& root, PresetKind kind) {
    return root.value(kind_key(kind), Json::array());
}

bool inherits_from(const Json& preset, std::string_view name) {
    const auto inherits = preset.find("inherits");
    if (inherits == preset.end()) {
        return false;
    }
    return names(*inherits, name) || (inherits->is_array() && std::ranges::any_of(*inherits, [&](const Json& parent) {
                                          return names(parent, name);
                                      }));
}

bool step_names(const Json& step, std::string_view type, std::string_view name) {
    return step.is_object() && names(step.value("type", Json{}), type) && names(step.value("name", Json{}), name);
}

bool names_in_a_step(const Json& workflow, std::string_view type, std::string_view name) {
    const auto steps = workflow.find("steps");
    return steps != workflow.end() && steps->is_array() &&
           std::ranges::any_of(*steps, [&](const Json& step) { return step_names(step, type, name); });
}

bool names_configure_preset(const Json& preset, PresetKind preset_kind, PresetKind kind, std::string_view name) {
    return kind == PresetKind::Configure && uses_configure_preset(preset_kind) &&
           names(preset.value("configurePreset", Json{}), name);
}

// Whether `preset`, of `preset_kind`, references the preset `name` of `kind`.
bool references(const Json& preset, PresetKind preset_kind, PresetKind kind, std::string_view name) {
    if (!preset.is_object()) {
        return false;
    }
    if (preset_kind == kind && inherits_from(preset, name)) {
        return true;
    }
    if (names_configure_preset(preset, preset_kind, kind, name)) {
        return true;
    }
    const auto type = step_type(kind);
    return preset_kind == PresetKind::Workflow && type && names_in_a_step(preset, *type, name);
}

void replace_in_inherits(Json& preset, std::string_view name, Replacement replacement) {
    Json& inherits = preset["inherits"];
    if (inherits.is_array()) {
        Json kept = Json::array();
        for (const Json& parent : inherits) {
            if (!names(parent, name)) {
                kept.push_back(parent);
            } else if (replacement) {
                kept.push_back(*replacement);
            }
        }
        inherits = std::move(kept);
    } else if (replacement) {
        inherits = *replacement;
    }
    if (!replacement && (inherits.is_string() || inherits.empty())) {
        preset.erase("inherits");
    }
}

void replace_in_steps(Json& workflow, std::string_view type, std::string_view name, Replacement replacement) {
    Json kept = Json::array();
    for (Json step : workflow.at("steps")) {
        const bool named = step_names(step, type, name);
        if (named && replacement) {
            step["name"] = *replacement;
        }
        if (!named || replacement) {
            kept.push_back(std::move(step));
        }
    }
    workflow["steps"] = std::move(kept);
}

// Renames (with a replacement) or removes (without one) each reference to the
// preset `name` of `kind` in the presets of `root`.
void replace_references(Json& root, PresetKind kind, std::string_view name, Replacement replacement) {
    for (const PresetKind preset_kind : AllPresetKinds) {
        if (!root.contains(kind_key(preset_kind))) {
            continue;
        }
        for (Json& preset : root.at(kind_key(preset_kind))) {
            if (!preset.is_object()) {
                continue;
            }
            if (preset_kind == kind && inherits_from(preset, name)) {
                replace_in_inherits(preset, name, replacement);
            }
            if (names_configure_preset(preset, preset_kind, kind, name)) {
                if (replacement) {
                    preset["configurePreset"] = *replacement;
                } else {
                    preset.erase("configurePreset");
                }
            }
            if (preset_kind == PresetKind::Workflow && step_type(kind) && names_in_a_step(preset, *step_type(kind), name)) {
                replace_in_steps(preset, *step_type(kind), name, replacement);
            }
        }
    }
}

bool is_hidden(const Json& preset) {
    const auto hidden = preset.find("hidden");
    return hidden != preset.end() && hidden->is_boolean() && hidden->get<bool>();
}

// A preset to delete, by its kind and its name.
struct PresetId {
    PresetKind kind;
    std::string name;
};

// The presets that CMake refuses once the preset `name` of `kind` is deleted:
// each build, test or package preset that is not hidden and whose own
// "configurePreset" names it.
std::vector<PresetId> dependents(const Json& root, PresetKind kind, std::string_view name) {
    std::vector<PresetId> found;
    for (const PresetKind preset_kind : AllPresetKinds) {
        for (const Json& preset : presets_of(root, preset_kind)) {
            if (preset.is_object() && !is_hidden(preset) && names_configure_preset(preset, preset_kind, kind, name)) {
                found.push_back(PresetId{.kind = preset_kind, .name = preset.at("name").get<std::string>()});
            }
        }
    }
    return found;
}

// Removes from `presets` each preset for which `removed` holds.
template <typename Predicate> void remove_presets(Json& presets, Predicate removed) {
    Json kept = Json::array();
    for (Json& preset : presets) {
        if (!removed(std::as_const(preset))) {
            kept.push_back(std::move(preset));
        }
    }
    presets = std::move(kept);
}

// Whether CMake accepts the workflow: it has steps and the first one is a
// configure step.
bool starts_with_configure_step(const Json& workflow) {
    const Json steps = workflow.value("steps", Json::array());
    return steps.is_array() && !steps.empty() && steps.front().is_object() &&
           names(steps.front().value("type", Json{}), "configure");
}

// Deletes the preset `name` of `kind`, its references, and, the same way,
// the presets that CMake would refuse without it.
void delete_with_dependents(Json& root, PresetKind kind, std::string_view name) {
    std::vector<PresetId> pending{PresetId{.kind = kind, .name = std::string{name}}};
    while (!pending.empty()) {
        const PresetId id = std::move(pending.back());
        pending.pop_back();
        std::ranges::move(dependents(root, id.kind, id.name), std::back_inserter(pending));
        replace_references(root, id.kind, id.name, std::nullopt);
        remove_presets(root.at(kind_key(id.kind)), [&](const Json& preset) { return names(preset.at("name"), id.name); });
    }
    if (root.contains(kind_key(PresetKind::Workflow))) {
        remove_presets(root.at(kind_key(PresetKind::Workflow)),
                       [](const Json& workflow) { return !starts_with_configure_step(workflow); });
    }
}

std::string to_text(const Json& root) {
    return root.dump(Indent) + '\n';
}

} // namespace

TextResult rename_preset(std::string_view text, PresetKind kind, std::string_view old_name, std::string_view new_name) {
    auto root = parse(text, kind, old_name);
    if (!root) {
        return std::unexpected{std::move(root.error())};
    }
    Json& presets = root->at(kind_key(kind));
    if (new_name.empty()) {
        return std::unexpected{std::string{"a preset needs a name"}};
    }
    if (new_name != old_name &&
        std::ranges::any_of(presets, [&](const Json& preset) { return names(preset.at("name"), new_name); })) {
        return std::unexpected{std::format(R"(the name "{}" is already used in "{}")", new_name, kind_key(kind))};
    }
    replace_references(*root, kind, old_name, new_name);
    for (Json& preset : presets) {
        if (names(preset.at("name"), old_name)) {
            preset["name"] = new_name;
        }
    }
    return to_text(*root);
}

std::expected<std::vector<PresetReference>, std::string> preset_references(std::string_view text, PresetKind kind,
                                                                          std::string_view name) {
    auto root = parse(text, kind, name);
    if (!root) {
        return std::unexpected{std::move(root.error())};
    }
    std::vector<PresetReference> found;
    for (const PresetKind preset_kind : AllPresetKinds) {
        for (const Json& preset : presets_of(*root, preset_kind)) {
            if (references(preset, preset_kind, kind, name)) {
                found.push_back(PresetReference{.kind = preset_kind, .name = preset.at("name").get<std::string>()});
            }
        }
    }
    return found;
}

TextResult delete_preset(std::string_view text, PresetKind kind, std::string_view name) {
    auto root = parse(text, kind, name);
    if (!root) {
        return std::unexpected{std::move(root.error())};
    }
    delete_with_dependents(*root, kind, name);
    return to_text(*root);
}

} // namespace agentic_cmake::presets
