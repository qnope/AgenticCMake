#pragma once

#include <nlohmann/json.hpp>

#include <functional>
#include <string_view>

#include "ai/chat.h"
#include "ai/fwd_decls.h"
#include "tool/fwd_decls.h"

// One tool the model may call: its definition, sent to the model, and its call on the project tools.

namespace agentic_cmake::ai {

// The call of a tool on the project tools, given its arguments, a JSON object already checked against the
// schema of its definition: the result text, or the message of its refusal.
using ToolFunction = std::function<ToolResult(tool::ProjectTools& tools, const nlohmann::json& arguments)>;

struct AiTool {
    ToolDefinition definition{};
    ToolFunction call{};
};

// Calls `tool` with the arguments text the model wrote. Refused when the text is not a JSON object, when a
// required argument of the schema is missing, or when an argument is not of the type or enumeration of its schema
// (check_arguments of tool_arguments.h); otherwise the result of tool.call.
ToolResult call_tool(const AiTool& tool, tool::ProjectTools& tools, std::string_view arguments);

}  // namespace agentic_cmake::ai
