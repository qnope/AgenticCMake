#include "ai/openai_format.h"

#include <QCoreApplication>
#include <QString>

#include "ai/chat.h"

namespace agentic_cmake::ai {

namespace {

using nlohmann::json;

constexpr const char* Context = "OpenAiFormat";

std::string role_name(Role role) {
    switch (role) {
        case Role::System: return "system";
        case Role::User: return "user";
        case Role::Assistant: return "assistant";
        case Role::Tool: return "tool";
    }
    return "user";
}

json tool_call_json(const ToolCall& call) {
    return json{{"id", call.id},
                {"type", "function"},
                {"function", {{"name", call.name}, {"arguments", call.arguments}}}};
}

json message_json(const ChatMessage& message) {
    json result{{"role", role_name(message.role)}, {"content", message.content}};
    if (message.role == Role::Tool) {
        result["tool_call_id"] = message.tool_call_id;
    }
    if (!message.tool_calls.empty()) {
        // An assistant message that only calls tools has no text: OpenAI wants a null content.
        if (message.content.empty()) {
            result["content"] = nullptr;
        }
        result["tool_calls"] = json::array();
        for (const ToolCall& call : message.tool_calls) {
            result["tool_calls"].push_back(tool_call_json(call));
        }
    }
    return result;
}

json tool_json(const ToolDefinition& tool) {
    return json{{"type", "function"},
                {"function",
                 {{"name", tool.name}, {"description", tool.description}, {"parameters", tool.parameters}}}};
}

std::unexpected<std::string> malformed() {
    return std::unexpected{
        QCoreApplication::translate(Context, "Malformed response of the provider").toStdString()};
}

std::unexpected<std::string> http_error(int http_status, const json& body) {
    const bool has_message = body.is_object() && body.contains("error") && body["error"].is_object() &&
                             body["error"].contains("message") && body["error"]["message"].is_string();
    if (has_message) {
        return std::unexpected{QCoreApplication::translate(Context, "HTTP %1: %2")
                                   .arg(http_status)
                                   .arg(QString::fromStdString(body["error"]["message"].get<std::string>()))
                                   .toStdString()};
    }
    return std::unexpected{QCoreApplication::translate(Context, "HTTP %1").arg(http_status).toStdString()};
}

// The reply of the message of the first choice; throws a json exception when a field has a wrong type.
ChatReply reply_of(const json& message) {
    ChatReply reply;
    if (message.contains("content") && !message["content"].is_null()) {
        reply.text = message["content"].get<std::string>();
    }
    if (message.contains("tool_calls") && !message["tool_calls"].is_null()) {
        for (const json& call : message["tool_calls"]) {
            const json& function = call.at("function");
            reply.tool_calls.push_back(ToolCall{.id = call.at("id").get<std::string>(),
                                                .name = function.at("name").get<std::string>(),
                                                .arguments = function.at("arguments").get<std::string>()});
        }
    }
    return reply;
}

}  // namespace

nlohmann::json openai_request_body(const ChatRequest& request, const std::string& model) {
    json body{{"model", model}, {"messages", json::array()}};
    for (const ChatMessage& message : request.messages) {
        body["messages"].push_back(message_json(message));
    }
    if (!request.tools.empty()) {
        body["tools"] = json::array();
        for (const ToolDefinition& tool : request.tools) {
            body["tools"].push_back(tool_json(tool));
        }
    }
    return body;
}

ChatResult read_openai_response(int http_status, std::string_view body) {
    const json parsed = json::parse(body, nullptr, false);
    if (http_status != 200) {
        return http_error(http_status, parsed);
    }
    const bool has_choice = parsed.is_object() && parsed.contains("choices") && parsed["choices"].is_array() &&
                            !parsed["choices"].empty();
    if (!has_choice) {
        return malformed();
    }
    try {
        return reply_of(parsed["choices"][0].at("message"));
    } catch (const json::exception&) {
        return malformed();
    }
}

std::string openai_endpoint(std::string_view base_url) {
    while (base_url.ends_with('/')) {
        base_url.remove_suffix(1);
    }
    return std::string{base_url} + "/chat/completions";
}

}  // namespace agentic_cmake::ai
