#pragma once

#include "presets/fwd_decls.h"

#include <expected>
#include <string>
#include <string_view>
#include <vector>

namespace agentic_cmake::presets {

// A preset that references another one, by its kind and its name.
struct PresetReference {
    PresetKind kind;
    std::string name;

    friend bool operator==(const PresetReference&, const PresetReference&) = default;
};

// Renames the preset `old_name` of `kind` in the text of a CMakePresets.json,
// with every reference to it: the "inherits" of its kind, the
// "configurePreset" of the build, test and package presets (for a configure
// preset) and the "name" of the workflow steps of its kind. A name already
// used in the kind, an unknown preset or an invalid text gives a message.
[[nodiscard]] std::expected<std::string, std::string> rename_preset(
    std::string_view text, PresetKind kind, std::string_view old_name, std::string_view new_name);

// The presets that reference the preset `name` of `kind` (by "inherits",
// "configurePreset" or a workflow step), each once, by kind then file order.
[[nodiscard]] std::expected<std::vector<PresetReference>, std::string> preset_references(
    std::string_view text, PresetKind kind, std::string_view name);

// Removes the preset `name` of `kind` and its references: the name leaves each
// "inherits" (removing the key when nothing is left), each "configurePreset"
// that names it is removed, and each workflow step that names it is removed.
// So that CMake still accepts the file, a build, test or package preset that
// is not hidden and whose own "configurePreset" named a deleted configure
// preset is deleted too, the same way, and so is a workflow left without
// steps or whose first step is no longer a configure step.
[[nodiscard]] std::expected<std::string, std::string> delete_preset(
    std::string_view text, PresetKind kind, std::string_view name);

} // namespace agentic_cmake::presets
