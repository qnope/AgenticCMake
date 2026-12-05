#pragma once

#include "presets/presets_file.h"

#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace agentic_cmake::presets {

// A change of one field of one preset of CMakePresets.json. `path` names the
// field from the preset object: {"binaryDir"}, one entry such as
// {"cacheVariables", "CMAKE_BUILD_TYPE"} or {"environment", "CC"}, or a nested
// field such as {"filter", "include", "name"}. An empty `value` removes the field.
struct FieldChange {
    PresetKind kind;
    std::string preset;
    std::vector<std::string> path;
    std::optional<Json> value;
};

// The new text of a CMakePresets.json, or a message that says why the edit is refused.
using EditResult = std::expected<std::string, std::string>;

// The text with only the field of `change` set or removed: the other keys keep
// their order, unknown fields stay, objects left empty by a removal are removed,
// and "version" is raised when the field needs a newer one. Indented by 2
// spaces, with a final newline. An unknown preset or an invalid text is refused.
[[nodiscard]] EditResult apply_field_change(std::string_view text, const FieldChange& change);

// The text with a new preset `name` appended to the array of `kind` (created if
// missing), "version" raised when the kind needs it (3 at least for a configure
// preset, which has no "generator"). An empty text gives a file of version 6.
// The preset has only its name, plus: "binaryDir"
// "${sourceDir}/build/${presetName}" for a configure preset, "configurePreset"
// for a build, test or package preset, and one "configure" step for a workflow
// preset, both with the first configure preset that is not hidden. A name
// already used in the kind, or a build, test, package or workflow preset when
// there is no configure preset that is not hidden, is refused.
[[nodiscard]] EditResult add_preset(std::string_view text, PresetKind kind, std::string_view name);

} // namespace agentic_cmake::presets
