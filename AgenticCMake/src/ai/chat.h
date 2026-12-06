#pragma once

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

#include "ai/fwd_decls.h"

// The conversation with a large language model, independent of the format of any provider.

namespace agentic_cmake::ai {

enum class Role { System, User, Assistant, Tool };

// A call of a tool asked by the model: its arguments are the JSON text the model wrote.
struct ToolCall {
    std::string id{};
    std::string name{};
    std::string arguments{};

    bool operator==(const ToolCall&) const = default;
};

// One message of the conversation. An assistant message may hold tool calls; a tool message
// answers the tool call of id tool_call_id with its result in content.
struct ChatMessage {
    Role role = Role::User;
    std::string content{};
    std::vector<ToolCall> tool_calls{};
    std::string tool_call_id{};

    bool operator==(const ChatMessage&) const = default;
};

// A tool the model may call: parameters is the JSON schema of its arguments.
struct ToolDefinition {
    std::string name{};
    std::string description{};
    nlohmann::json parameters{};

    bool operator==(const ToolDefinition&) const = default;
};

struct ChatRequest {
    std::vector<ChatMessage> messages{};
    std::vector<ToolDefinition> tools{};

    bool operator==(const ChatRequest&) const = default;
};

// The answer of the model: a text, tool calls, or both.
struct ChatReply {
    std::string text{};
    std::vector<ToolCall> tool_calls{};

    bool operator==(const ChatReply&) const = default;
};

}  // namespace agentic_cmake::ai
