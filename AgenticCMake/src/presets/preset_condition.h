#pragma once

#include "presets/fwd_decls.h"

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace agentic_cmake::presets {

// The types of the conditions that have a form; allOf, anyOf and not have none.
enum class ConditionType { Equals, NotEquals, InList, NotInList, Matches, NotMatches, Const };

inline constexpr std::size_t ConditionTypeCount = 7;

inline constexpr std::array<ConditionType, ConditionTypeCount> AllConditionTypes{
    ConditionType::Equals,  ConditionType::NotEquals,  ConditionType::InList, ConditionType::NotInList,
    ConditionType::Matches, ConditionType::NotMatches, ConditionType::Const};

// The "type" of a condition in the file, such as "notEquals".
[[nodiscard]] std::string_view condition_type_name(ConditionType type);

// The form fields of a simple condition. Only the fields of `type` are used:
// lhs and rhs (equals, notEquals), string and list (inList, notInList),
// string and regex (matches, notMatches), value (const).
struct ConditionForm {
    ConditionType type = ConditionType::Equals;
    std::string lhs;
    std::string rhs;
    std::string string;
    std::vector<std::string> list;
    std::string regex;
    bool value = false;
};

// The form of a simple condition. A compound condition, null, or a condition
// whose fields the form cannot hold all (a missing field, a field of another
// JSON type, an unknown key) gives none: it is only shown as JSON text.
[[nodiscard]] std::optional<ConditionForm> condition_form(const Json& condition);

// The condition of a form: "type", then the fields of its type only.
[[nodiscard]] Json condition_json(const ConditionForm& form);

// The JSON text of a condition, indented by 2 spaces.
[[nodiscard]] std::string condition_text(const Json& condition);

} // namespace agentic_cmake::presets
