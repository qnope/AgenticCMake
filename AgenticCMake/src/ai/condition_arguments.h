#pragma once

#include <nlohmann/json_fwd.hpp>

#include <optional>
#include <string_view>

#include "ai/tool_arguments.h"
#include "cmake/fwd_decls.h"

// The JSON objects of a block condition and of a configuration term: read from the arguments of a tool, written
// for the read tools, and their JSON schemas for the tool definitions.
//
// A block condition is `{"option": {"name", "negated"}, "compiler": {"compilers", "negated"},
// "platform": {"platforms", "negated"}}`, each term optional; a configuration term is
// `{"configurations", "negated"}`. The values are the snake_case texts of enum_text; `negated` is false when absent.

namespace agentic_cmake::ai {

// The condition of the JSON object `condition`. Refused like the getters of tool_arguments.h: "Argument <term> must
// be an object", "Missing argument name", "Argument platforms must be one of: windows, apple, linux", ...
Argument<cmake::BlockCondition> read_block_condition(const nlohmann::json& condition);
// The configuration term of the JSON object `term`, refused with "Argument configuration must be an object" when
// it is not one.
Argument<cmake::ConfigurationTerm> read_configuration_term(const nlohmann::json& term);

// The argument `name` of `arguments` read as above: nullopt when it is absent, refused with "Argument <name> must
// be an object" when it is not an object.
Argument<std::optional<cmake::BlockCondition>> optional_condition_argument(const nlohmann::json& arguments,
                                                                           std::string_view name);
Argument<std::optional<cmake::ConfigurationTerm>> optional_configuration_argument(const nlohmann::json& arguments,
                                                                                  std::string_view name);

// The JSON objects that the read functions read back: each present term with `negated`, no absent term.
nlohmann::json block_condition_json(const cmake::BlockCondition& condition);
nlohmann::json configuration_term_json(const cmake::ConfigurationTerm& term);

// The JSON schemas of the two objects.
nlohmann::json block_condition_schema();
nlohmann::json configuration_term_schema();

}  // namespace agentic_cmake::ai
