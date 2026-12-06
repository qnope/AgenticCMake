#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <vector>

#include "ai/chat.h"
#include "ai/large_language_model_provider.h"
#include "ai/mock_provider.h"

using namespace agentic_cmake;
using ai::ChatMessage;
using ai::ChatReply;
using ai::ChatRequest;
using ai::ChatResult;
using ai::Role;
using ai::ToolCall;
using ai::ToolDefinition;

namespace {

ChatRequest request_with_prompt(const std::string& prompt) {
    return ChatRequest{.messages = {ChatMessage{.role = Role::User, .content = prompt}}};
}

// Sends the request through the provider interface and keeps the result its callback gets.
struct SentRequest {
    std::optional<ChatResult> result;
    int calls = 0;
};

ai::RequestId send(ai::LargeLanguageModelProvider& provider, const ChatRequest& request, SentRequest& sent) {
    return provider.send(request, [&sent](ChatResult result) {
        sent.result = std::move(result);
        ++sent.calls;
    });
}

}  // namespace

TEST(MockProvider, EachRequestGetsTheNextScriptedReplyInOrder) {
    ai::MockProvider mock{{ChatReply{.text = "first"}, ChatReply{.text = "second"}}};
    SentRequest first;
    SentRequest second;
    send(mock, request_with_prompt("one"), first);
    send(mock, request_with_prompt("two"), second);
    EXPECT_EQ(first.result, ChatResult{ChatReply{.text = "first"}});
    EXPECT_EQ(second.result, ChatResult{ChatReply{.text = "second"}});
}

TEST(MockProvider, AScriptedReplyKeepsItsToolCalls) {
    const ChatReply reply{.tool_calls = {ToolCall{.id = "call_1", .name = "add_source", .arguments = R"({"path":"a.cpp"})"}}};
    ai::MockProvider mock{{reply}};
    SentRequest sent;
    send(mock, request_with_prompt("one"), sent);
    ASSERT_TRUE(sent.result.has_value());
    EXPECT_EQ(*sent.result, ChatResult{reply});
}

TEST(MockProvider, KeepsEachRequestInOrderWithItsMessagesAndToolDefinitions) {
    ai::MockProvider mock{{ChatReply{.text = "first"}, ChatReply{.text = "second"}}};
    const ToolDefinition definition{.name = "read_state",
                                    .description = "Reads the state",
                                    .parameters = {{"type", "object"}, {"properties", nlohmann::json::object()}}};
    const ChatRequest first{.messages = {ChatMessage{.role = Role::System, .content = "system"},
                                         ChatMessage{.role = Role::User, .content = "one"}},
                            .tools = {definition}};
    const ChatRequest second{
        .messages = {ChatMessage{.role = Role::User, .content = "one"},
                     ChatMessage{.role = Role::Assistant,
                                 .tool_calls = {ToolCall{.id = "call_1", .name = "read_state", .arguments = "{}"}}},
                     ChatMessage{.role = Role::Tool, .content = "{}", .tool_call_id = "call_1"}},
        .tools = {definition}};
    SentRequest ignored;
    send(mock, first, ignored);
    send(mock, second, ignored);
    EXPECT_EQ(mock.requests(), (std::vector<ChatRequest>{first, second}));
}

TEST(MockProvider, NoScriptedReplyLeftGivesAnError) {
    ai::MockProvider mock{{ChatReply{.text = "only"}}};
    SentRequest first;
    SentRequest second;
    send(mock, request_with_prompt("one"), first);
    send(mock, request_with_prompt("two"), second);
    ASSERT_TRUE(second.result.has_value());
    EXPECT_EQ(*second.result, ChatResult{std::unexpected{std::string{"No scripted reply"}}});
    EXPECT_EQ(second.calls, 1);
}

TEST(MockProvider, AScriptedErrorIsGivenToTheCallback) {
    ai::MockProvider mock{{std::unexpected{std::string{"HTTP 401"}}}};
    SentRequest sent;
    send(mock, request_with_prompt("one"), sent);
    ASSERT_TRUE(sent.result.has_value());
    EXPECT_EQ(*sent.result, ChatResult{std::unexpected{std::string{"HTTP 401"}}});
}

TEST(MockProvider, AHeldReplyIsGivenOnlyWhenReleased) {
    ai::MockProvider mock{{ChatReply{.text = "first"}, ChatReply{.text = "second"}}};
    mock.hold_replies();
    SentRequest first;
    SentRequest second;
    send(mock, request_with_prompt("one"), first);
    send(mock, request_with_prompt("two"), second);
    EXPECT_EQ(first.calls, 0);
    EXPECT_EQ(second.calls, 0);
    EXPECT_EQ(mock.held_count(), 2U);

    mock.release_next();
    EXPECT_EQ(first.calls, 1);
    EXPECT_EQ(second.calls, 0);
    ASSERT_TRUE(first.result.has_value());
    EXPECT_EQ(*first.result, ChatResult{ChatReply{.text = "first"}});

    mock.release_next();
    EXPECT_EQ(second.calls, 1);
    EXPECT_EQ(*second.result, ChatResult{ChatReply{.text = "second"}});
    EXPECT_EQ(mock.held_count(), 0U);
}

TEST(MockProvider, AHeldRequestCancelledBeforeItsReleaseNeverGetsItsReply) {
    ai::MockProvider mock{{ChatReply{.text = "first"}, ChatReply{.text = "second"}}};
    mock.hold_replies();
    SentRequest cancelled;
    SentRequest kept;
    const ai::RequestId id = send(mock, request_with_prompt("one"), cancelled);
    send(mock, request_with_prompt("two"), kept);
    ai::LargeLanguageModelProvider& provider = mock;
    provider.cancel(id);

    mock.release_next();
    mock.release_next();
    EXPECT_EQ(cancelled.calls, 0);
    EXPECT_EQ(kept.calls, 1);
    ASSERT_TRUE(kept.result.has_value());
    EXPECT_EQ(*kept.result, ChatResult{ChatReply{.text = "second"}});
}

TEST(MockProvider, ScriptsTwoRepliesThenRefusesAThirdRequest) {
    ai::MockProvider mock{{ChatReply{.text = "first"}, ChatReply{.text = "second"}}};
    ai::LargeLanguageModelProvider& provider = mock;
    std::vector<ChatResult> results;
    const auto keep = [&results](ChatResult result) { results.push_back(std::move(result)); };
    provider.send(request_with_prompt("one"), keep);
    provider.send(request_with_prompt("two"), keep);
    provider.send(request_with_prompt("three"), keep);
    EXPECT_EQ(results, (std::vector<ChatResult>{ChatReply{.text = "first"}, ChatReply{.text = "second"},
                                                std::unexpected{std::string{"No scripted reply"}}}));
    EXPECT_EQ(mock.requests(), (std::vector<ChatRequest>{request_with_prompt("one"), request_with_prompt("two"),
                                                         request_with_prompt("three")}));
}
