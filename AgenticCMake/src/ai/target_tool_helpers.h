#pragma once

#include <nlohmann/json.hpp>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "ai/ai_tool.h"
#include "ai/tool_arguments.h"
#include "model/fwd_decls.h"
#include "tool/fwd_decls.h"
#include "tool/project_tools.h"

// The helpers of the target tools of target_tool_calls.cpp and target_value_tool_calls.cpp.

namespace agentic_cmake::ai::target_tool_helpers {

// The result of an edit of ProjectTools: "OK", or its refusal.
inline ToolResult done(const tool::ProjectTools::Done& result) {
    if (!result) {
        return std::unexpected(result.error());
    }
    return "OK";
}

// Calls `edit` with the value of each argument, once every one is given; the first refusal otherwise.
template <class Edit, class... T>
ToolResult with_arguments(Edit edit, Argument<T>... arguments) {
    std::optional<std::string> refusal;
    ((refusal = refusal || arguments ? refusal : std::optional{arguments.error()}), ...);
    if (refusal) {
        return std::unexpected(*refusal);
    }
    return done(edit(std::move(*arguments)...));
}

// An index argument; a negative one becomes an index out of range, which ProjectTools refuses.
inline Argument<std::size_t> index_argument(const nlohmann::json& arguments, std::string_view name) {
    return integer_argument(arguments, name).transform([](std::int64_t index) {
        return static_cast<std::size_t>(index);
    });
}

// The JSON schemas of the properties of the arguments, with their description for the model.
inline nlohmann::json described(nlohmann::json schema, std::string_view description) {
    schema["description"] = description;
    return schema;
}

inline nlohmann::json text(std::string_view description) { return described({{"type", "string"}}, description); }

inline nlohmann::json integer(std::string_view description) {
    return described({{"type", "integer"}, {"minimum", 0}}, description);
}

inline nlohmann::json boolean(std::string_view description) { return described({{"type", "boolean"}}, description); }

template <class Enum>
nlohmann::json choice(std::string_view description) {
    return described(enum_schema<Enum>(), description);
}

inline nlohmann::json target_property() { return text("The name of the target"); }

// A tool whose arguments are a JSON object of these properties.
inline AiTool make_tool(std::string name, std::string description, nlohmann::json properties,
                        const std::vector<std::string>& required, ToolFunction call) {
    return AiTool{.definition = {.name = std::move(name),
                                 .description = std::move(description),
                                 .parameters = {{"type", "object"},
                                                {"properties", std::move(properties)},
                                                {"required", required}}},
                  .call = std::move(call)};
}

// add_value, remove_value, remove_values, change_value, change_visibility, add_source and
// set_precompile_headers_reuse (target_value_tool_calls.cpp).
std::vector<AiTool> value_tools();

}  // namespace agentic_cmake::ai::target_tool_helpers
