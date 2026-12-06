#pragma once

#include "presets/preset_edits.h"

#include <optional>
#include <string>
#include <string_view>

namespace agentic_cmake::presets {

// One cache variable of a configure preset as the editor writes it: a type
// (nullopt for none) and a value always written as a string.
struct CacheVariable {
    std::string name;
    std::optional<std::string> type;
    std::string value;
};

// The add, edit or rename of a cache variable of the configure preset `preset`.
// An empty `old_name` adds or replaces `variable`; an `old_name` equal to its
// name edits it (or overrides an inherited one); any other `old_name` renames it.
struct CacheVariableChange {
    std::string preset;
    std::string old_name;
    CacheVariable variable;
};

// The text with `change` written in the preset's own "cacheVariables" (created
// if missing): a new name is appended, an own name is replaced in place, a
// renamed entry keeps its position. "NAME": "value" without a type,
// "NAME": {"type": "TYPE", "value": "value"} with one. The other keys keep
// their order, indented by 2 spaces, with a final newline. An empty name, a
// renamed name the preset does not have, a new name of another own entry and
// an unknown preset are refused with a message.
[[nodiscard]] EditResult set_cache_variable(std::string_view text, const CacheVariableChange& change);

// The text without the own cache variable `name` of the configure preset
// `preset`, and without "cacheVariables" when it is left empty. A name that the
// preset does not have itself is refused with a message.
[[nodiscard]] EditResult remove_cache_variable(std::string_view text, std::string_view preset,
                                               std::string_view name);

} // namespace agentic_cmake::presets
