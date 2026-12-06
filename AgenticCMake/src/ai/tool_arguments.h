#pragma once

#include <nlohmann/json_fwd.hpp>

#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "ai/fwd_decls.h"

// The checks of the arguments of a tool: each one gives the value of an argument, or the refusal the model reads.

namespace agentic_cmake::ai {

// The block of a value that set_condition asks for: unconditional, a new if() block, a branch of a chain.
enum class BlockKind { None, New, Branch };

template <class T>
using Argument = std::expected<T, std::string>;

// The arguments text parsed; refused with "The arguments are not a JSON object" unless it is a JSON object.
Argument<nlohmann::json> parse_arguments(std::string_view text);

// Checks `arguments` against the JSON schema of a tool: each name of `required` in order ("Missing argument
// <name>"), then each property with a schema, in the order of the names: its `type` (string, integer, boolean,
// array of strings, array of objects) and its `enum`.
std::expected<void, std::string> check_arguments(const nlohmann::json& schema, const nlohmann::json& arguments);

// The argument `name` of the JSON object `arguments`: refused with "Missing argument <name>" when it is absent and
// with "Argument <name> must be <type>" when it is of another JSON type. The optional_ ones give nullopt when it
// is absent.
Argument<std::string> string_argument(const nlohmann::json& arguments, std::string_view name);
Argument<std::int64_t> integer_argument(const nlohmann::json& arguments, std::string_view name);
Argument<bool> boolean_argument(const nlohmann::json& arguments, std::string_view name);
Argument<std::vector<std::string>> strings_argument(const nlohmann::json& arguments, std::string_view name);
Argument<std::vector<nlohmann::json>> objects_argument(const nlohmann::json& arguments, std::string_view name);
Argument<std::optional<std::string>> optional_string_argument(const nlohmann::json& arguments, std::string_view name);
Argument<std::optional<std::int64_t>> optional_integer_argument(const nlohmann::json& arguments,
                                                                std::string_view name);
Argument<std::optional<bool>> optional_boolean_argument(const nlohmann::json& arguments, std::string_view name);
Argument<std::optional<std::vector<std::string>>> optional_strings_argument(const nlohmann::json& arguments,
                                                                            std::string_view name);
Argument<std::optional<std::vector<nlohmann::json>>> optional_objects_argument(const nlohmann::json& arguments,
                                                                               std::string_view name);

// An enumeration argument, written in snake_case: a string, refused with "Argument <name> must be one of:
// <values>" when it is no value of the enumeration. Enum is one of model::Visibility, model::SettingCategory,
// model::TargetType, presets::PresetKind, model::QtAuto (automoc, autouic, autorcc), BlockKind, cmake::Compiler,
// cmake::Platform, cmake::Configuration.
template <class Enum>
Argument<Enum> enum_argument(const nlohmann::json& arguments, std::string_view name);
template <class Enum>
Argument<std::optional<Enum>> optional_enum_argument(const nlohmann::json& arguments, std::string_view name);
// The text of an enumerator, and the JSON schema `{"type": "string", "enum": [<values>]}` of the enumeration.
template <class Enum>
std::string enum_text(Enum value);
template <class Enum>
nlohmann::json enum_schema();

}  // namespace agentic_cmake::ai
