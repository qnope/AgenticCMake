#include <gtest/gtest.h>

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

#include "ai/chat.h"
#include "ai/openai_format.h"

using namespace agentic_cmake;
using ai::ChatMessage;
using ai::ChatReply;
using ai::ChatRequest;
using ai::Role;
using ai::ToolCall;
using ai::ToolDefinition;
using nlohmann::json;

namespace {

const ToolCall FirstCall{.id = "call_1", .name = "add_target", .arguments = R"({"name":"app"})"};
const ToolCall SecondCall{.id = "call_2", .name = "link", .arguments = R"({"from":"app","to":"core"})"};

ChatRequest conversation_with_tool_calls() {
    return ChatRequest{.messages = {
                           ChatMessage{.role = Role::System, .content = "You edit CMake projects."},
                           ChatMessage{.role = Role::User, .content = "Add an app linked to core."},
                           ChatMessage{.role = Role::Assistant, .tool_calls = {FirstCall, SecondCall}},
                           ChatMessage{.role = Role::Tool, .content = "Target app added", .tool_call_id = "call_1"},
                           ChatMessage{.role = Role::Tool, .content = "app links core", .tool_call_id = "call_2"},
                       }};
}

std::vector<ToolDefinition> two_tool_definitions() {
    return {
        ToolDefinition{.name = "add_target",
                       .description = "Adds a target",
                       .parameters = json{{"type", "object"}, {"properties", {{"name", {{"type", "string"}}}}}}},
        ToolDefinition{.name = "link", .description = "Links two targets", .parameters = json{{"type", "object"}}},
    };
}

json expected_tool_call(const ToolCall& call) {
    return json{{"id", call.id},
                {"type", "function"},
                {"function", {{"name", call.name}, {"arguments", call.arguments}}}};
}

ai::ChatResult error(const std::string& message) { return std::unexpected{message}; }

}  // namespace

TEST(OpenAiFormat, WritesTheModelAndTheMessagesInOrder) {
    const json body = ai::openai_request_body(conversation_with_tool_calls(), "gpt-test");

    EXPECT_EQ(body.at("model"), "gpt-test");
    const json expected_messages = json::array({
        json{{"role", "system"}, {"content", "You edit CMake projects."}},
        json{{"role", "user"}, {"content", "Add an app linked to core."}},
        json{{"role", "assistant"},
             {"content", nullptr},
             {"tool_calls", json::array({expected_tool_call(FirstCall), expected_tool_call(SecondCall)})}},
        json{{"role", "tool"}, {"tool_call_id", "call_1"}, {"content", "Target app added"}},
        json{{"role", "tool"}, {"tool_call_id", "call_2"}, {"content", "app links core"}},
    });
    EXPECT_EQ(body.at("messages"), expected_messages);
}

TEST(OpenAiFormat, WritesTheArgumentsOfAToolCallAsAJsonString) {
    const json body = ai::openai_request_body(conversation_with_tool_calls(), "gpt-test");

    const json& arguments = body.at("messages").at(2).at("tool_calls").at(0).at("function").at("arguments");
    ASSERT_TRUE(arguments.is_string());
    EXPECT_EQ(arguments.get<std::string>(), FirstCall.arguments);
}

TEST(OpenAiFormat, WritesOneFunctionToolPerDefinition) {
    ChatRequest request = conversation_with_tool_calls();
    request.tools = two_tool_definitions();

    const json body = ai::openai_request_body(request, "gpt-test");

    const json expected_tools = json::array({
        json{{"type", "function"},
             {"function",
              {{"name", "add_target"},
               {"description", "Adds a target"},
               {"parameters", request.tools[0].parameters}}}},
        json{{"type", "function"},
             {"function",
              {{"name", "link"}, {"description", "Links two targets"}, {"parameters", request.tools[1].parameters}}}},
    });
    EXPECT_EQ(body.at("tools"), expected_tools);
}

TEST(OpenAiFormat, WritesNoSamplingChoiceOrStreamingField) {
    ChatRequest request = conversation_with_tool_calls();
    request.tools = two_tool_definitions();

    const json body = ai::openai_request_body(request, "gpt-test");

    for (const char* field : {"temperature", "top_p", "n", "tool_choice", "stream"}) {
        EXPECT_FALSE(body.contains(field)) << field;
    }
}

TEST(OpenAiFormat, ReadsTheTextOfAReplyWithNoToolCall) {
    const std::string body = R"({"choices":[{"index":0,"message":{"role":"assistant","content":"Done."}}]})";

    EXPECT_EQ(ai::read_openai_response(200, body), ai::ChatResult{ChatReply{.text = "Done."}});
}

TEST(OpenAiFormat, ReadsTheToolCallsOfAReplyInOrder) {
    const json body = {
        {"choices",
         json::array({json{{"message",
                            {{"role", "assistant"},
                             {"content", nullptr},
                             {"tool_calls",
                              json::array({expected_tool_call(FirstCall), expected_tool_call(SecondCall)})}}}}})}};

    const ai::ChatResult expected = ChatReply{.text = "", .tool_calls = {FirstCall, SecondCall}};
    EXPECT_EQ(ai::read_openai_response(200, body.dump()), expected);
}

TEST(OpenAiFormat, ABodyThatIsNotJsonIsMalformed) {
    EXPECT_EQ(ai::read_openai_response(200, "<html>oops</html>"),
              error("Malformed response of the provider"));
}

TEST(OpenAiFormat, ABodyWithNoChoiceIsMalformed) {
    EXPECT_EQ(ai::read_openai_response(200, R"({"choices":[]})"),
              error("Malformed response of the provider"));
    EXPECT_EQ(ai::read_openai_response(200, R"({"id":"x"})"),
              error("Malformed response of the provider"));
}

TEST(OpenAiFormat, AnHttpErrorWithAMessageGivesTheStatusAndTheMessage) {
    EXPECT_EQ(ai::read_openai_response(401, R"({"error":{"message":"bad key"}})"),
              error("HTTP 401: bad key"));
}

TEST(OpenAiFormat, AnHttpErrorWithAnotherBodyGivesTheStatus) {
    EXPECT_EQ(ai::read_openai_response(500, "Internal Server Error"),
              error("HTTP 500"));
    EXPECT_EQ(ai::read_openai_response(500, R"({"error":"down"})"),
              error("HTTP 500"));
}

TEST(OpenAiFormat, TheEndpointIsTheChatCompletionsPathOfTheBaseUrl) {
    EXPECT_EQ(ai::openai_endpoint("https://api.anthropic.com/v1"), "https://api.anthropic.com/v1/chat/completions");
}
