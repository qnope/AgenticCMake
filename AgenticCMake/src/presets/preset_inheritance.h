#pragma once

#include "presets/fwd_decls.h"

#include <nlohmann/json.hpp>

#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace agentic_cmake::presets {

// One value of a resolved preset: its key, its value, and the name of the
// preset that gives it (the preset itself for an own value).
struct ResolvedValue {
    std::string key;
    Json value;
    std::string origin;
};

// A list of resolved values, in the order: own values in the order of the
// preset, then the values of each parent in the order of `inherits`.
struct ResolvedValues {
    std::vector<ResolvedValue> values;

    // The value of `key`, or nothing when no preset gives it.
    [[nodiscard]] std::optional<ResolvedValue> find(std::string_view key) const;
};

// A preset with its inherited values. `fields` holds every field except
// "environment" and "cacheVariables", which are merged per entry.
struct ResolvedPreset {
    ResolvedValues fields;
    ResolvedValues environment;
    ResolvedValues cache_variables;
};

// Resolves the preset `name` of `presets` (the presets of one kind) through
// its `inherits` (a string or a list): an own value first, else the value of
// the first parent, in order and depth first, that has it. As in CMake,
// "name", "hidden", "inherits", "displayName" and "description" are never
// inherited. An unknown preset or parent, or an inheritance cycle, gives a
// message that names the presets.
[[nodiscard]] std::expected<ResolvedPreset, std::string> resolve_preset(const std::vector<Preset>& presets,
                                                                         std::string_view name);

} // namespace agentic_cmake::presets
