#include <gtest/gtest.h>

#include <functional>
#include <memory>
#include <ranges>
#include <string>
#include <utility>
#include <vector>

#include "ai/agent.h"
#include "ai/chat.h"
#include "ai/large_language_model_provider.h"
#include "ai/mock_provider.h"
#include "ai/transcript.h"

using namespace agentic_cmake::ai;

namespace {

const std::string SystemPrompt = "You edit CMake projects.";

std::vector<ToolDefinition> tool_definitions() {
    return {ToolDefinition{.name = "add_source", .description = "Adds a source", .parameters = {{"type", "object"}}},
            ToolDefinition{.name = "apply", .description = "Applies the edits", .parameters = {{"type", "object"}}}};
}

ToolCall call(const std::string& id, const std::string& name, const std::string& arguments = "{}") {
    return ToolCall{.id = id, .name = name, .arguments = arguments};
}

ChatReply calls_reply(std::vector<ToolCall> calls) { return ChatReply{.tool_calls = std::move(calls)}; }

ChatMessage system_message() { return ChatMessage{.role = Role::System, .content = SystemPrompt}; }
ChatMessage user_message(const std::string& text) { return ChatMessage{.role = Role::User, .content = text}; }
ChatMessage assistant_message(const std::string& text, std::vector<ToolCall> calls = {}) {
    return ChatMessage{.role = Role::Assistant, .content = text, .tool_calls = std::move(calls)};
}
ChatMessage tool_message(const std::string& call_id, const std::string& content) {
    return ChatMessage{.role = Role::Tool, .content = content, .tool_call_id = call_id};
}

// The tools of the tests: each call is kept; its result is given at once (`<name> done`, or the
// refusal of refused_name), or kept for the test to give later when deferred is set.
struct FakeTools {
    std::vector<ToolCall> calls;
    std::vector<Agent::ToolResultCallback> waiting;
    std::string refused_name;
    bool deferred = false;
    std::function<void()> on_call = [] {};

    Agent::ToolCallback callback() {
        return [this](const ToolCall& tool_call, Agent::ToolResultCallback on_result) {
            calls.push_back(tool_call);
            on_call();
            if (deferred) {
                waiting.push_back(std::move(on_result));
            } else if (tool_call.name == refused_name) {
                on_result(std::unexpected{std::string{"Target app not found"}});
            } else {
                on_result(tool_call.name + " done");
            }
        };
    }
};

// A provider that keeps each callback for the test to call, even after a cancel.
struct ManualProvider final : LargeLanguageModelProvider {
    std::vector<ReplyCallback> callbacks;
    std::vector<RequestId> cancelled;

    RequestId send(const ChatRequest&, ReplyCallback callback) override {
        callbacks.push_back(std::move(callback));
        return callbacks.size() + 100;
    }
    void cancel(RequestId id) override { cancelled.push_back(id); }
};

struct AgentTest : testing::Test {
    FakeTools tools;
    Agent agent{SystemPrompt, tool_definitions(), tools.callback()};

    std::shared_ptr<MockProvider> mock(std::vector<ChatResult> results) {
        return std::make_shared<MockProvider>(std::move(results));
    }

    std::vector<EntryKind> kinds() const {
        return agent.transcript().entries() | std::views::transform(&TranscriptEntry::kind) |
               std::ranges::to<std::vector>();
    }
};

}  // namespace

TEST_F(AgentTest, ATextReplySendsOneRequestAndEndsThePrompt) {
    auto provider = mock({ChatReply{.text = "Done"}});

    EXPECT_TRUE(agent.send_prompt(provider, "Add main.cpp"));

    ASSERT_EQ(provider->requests().size(), 1U);
    EXPECT_EQ(provider->requests()[0],
              (ChatRequest{.messages = {system_message(), user_message("Add main.cpp")}, .tools = tool_definitions()}));
    EXPECT_EQ(agent.transcript().entries(),
              (std::vector<TranscriptEntry>{{.kind = EntryKind::Prompt, .text = "Add main.cpp"},
                                            {.kind = EntryKind::Reply, .text = "Done"}}));
    EXPECT_FALSE(agent.running());
}

TEST_F(AgentTest, TwoToolCallsRunInOrderAndTheirResultsAreSentNext) {
    const std::vector<ToolCall> calls{call("c1", "add_source", R"({"path":"a.cpp"})"), call("c2", "apply")};
    auto provider = mock({ChatReply{.text = "Working", .tool_calls = calls}, ChatReply{.text = "Done"}});

    agent.send_prompt(provider, "Add a.cpp");

    EXPECT_EQ(tools.calls, calls);
    ASSERT_EQ(provider->requests().size(), 2U);
    EXPECT_EQ(provider->requests()[1].messages,
              (std::vector{system_message(), user_message("Add a.cpp"), assistant_message("Working", calls),
                           tool_message("c1", "add_source done"), tool_message("c2", "apply done")}));
}

TEST_F(AgentTest, ARefusedCallSendsItsRefusalAsAnErrorAndTheLoopGoesOn) {
    tools.refused_name = "add_source";
    auto provider = mock({calls_reply({call("c1", "add_source")}), ChatReply{.text = "Sorry"}});

    agent.send_prompt(provider, "Add a.cpp");

    ASSERT_EQ(provider->requests().size(), 2U);
    EXPECT_EQ(provider->requests()[1].messages.back(), tool_message("c1", "Error: Target app not found"));
    EXPECT_EQ(agent.transcript().entries().back(), (TranscriptEntry{.kind = EntryKind::Reply, .text = "Sorry"}));
}

TEST_F(AgentTest, TheLoopGoesOnUntilAReplyHasNoToolCall) {
    auto provider = mock({calls_reply({call("c1", "add_source")}), calls_reply({call("c2", "add_source")}),
                          calls_reply({call("c3", "apply")}), ChatReply{.text = "Done"}});

    agent.send_prompt(provider, "Add sources");

    EXPECT_EQ(provider->requests().size(), 4U);
    EXPECT_EQ(tools.calls.size(), 3U);
    EXPECT_FALSE(agent.running());
}

TEST_F(AgentTest, TheNextRequestWaitsForAResultGivenLater) {
    tools.deferred = true;
    auto provider = mock({calls_reply({call("c1", "apply")}), ChatReply{.text = "Done"}});

    agent.send_prompt(provider, "Apply");
    EXPECT_EQ(provider->requests().size(), 1U);
    EXPECT_TRUE(agent.running());

    ASSERT_EQ(tools.waiting.size(), 1U);
    tools.waiting[0]("Applied");

    ASSERT_EQ(provider->requests().size(), 2U);
    EXPECT_EQ(provider->requests()[1].messages.back(), tool_message("c1", "Applied"));
    EXPECT_FALSE(agent.running());
}

TEST_F(AgentTest, EachCallAddsAToolCallEntryAtItsStartAndAToolResultEntryAtItsResult) {
    tools.deferred = true;
    auto provider = mock({calls_reply({call("c1", "add_source", R"({"path":"a.cpp"})")}), ChatReply{.text = "Done"}});

    agent.send_prompt(provider, "Add a.cpp");
    EXPECT_EQ(kinds(), (std::vector{EntryKind::Prompt, EntryKind::ToolCall}));
    EXPECT_EQ(agent.transcript().entries().back(),
              (TranscriptEntry{.kind = EntryKind::ToolCall, .text = R"({"path":"a.cpp"})", .tool_name = "add_source"}));

    tools.waiting[0](std::unexpected{std::string{"Target app not found"}});

    EXPECT_EQ(kinds(), (std::vector{EntryKind::Prompt, EntryKind::ToolCall, EntryKind::ToolResult, EntryKind::Reply}));
    EXPECT_EQ(agent.transcript().entries()[2],
              (TranscriptEntry{.kind = EntryKind::ToolResult, .text = "Target app not found", .refused = true}));
}

TEST_F(AgentTest, ASecondPromptSendsTheMessagesOfTheFirstOneThenTheNewPrompt) {
    const std::vector<ToolCall> calls{call("c1", "add_source")};
    auto provider = mock({calls_reply(calls), ChatReply{.text = "Done"}, ChatReply{.text = "Again"}});

    agent.send_prompt(provider, "First");
    agent.send_prompt(provider, "Second");

    ASSERT_EQ(provider->requests().size(), 3U);
    EXPECT_EQ(provider->requests()[2].messages,
              (std::vector{system_message(), user_message("First"), assistant_message("", calls),
                           tool_message("c1", "add_source done"), assistant_message("Done"),
                           user_message("Second")}));
}

TEST_F(AgentTest, AnErrorOfTheProviderEndsThePromptAndKeepsTheMessagesBeforeIt) {
    auto provider = mock({std::unexpected{std::string{"Network error"}}, ChatReply{.text = "Hello"}});

    agent.send_prompt(provider, "First");

    EXPECT_EQ(agent.transcript().entries().back(), (TranscriptEntry{.kind = EntryKind::Error, .text = "Network error"}));
    EXPECT_FALSE(agent.running());

    agent.send_prompt(provider, "Second");
    EXPECT_EQ(provider->requests()[1].messages,
              (std::vector{system_message(), user_message("First"), user_message("Second")}));
}

TEST_F(AgentTest, APromptWhileAnotherRunsIsRefused) {
    auto provider = mock({ChatReply{.text = "Done"}, ChatReply{.text = "Other"}});
    provider->hold_replies();

    agent.send_prompt(provider, "First");

    EXPECT_FALSE(agent.send_prompt(provider, "Second"));
    EXPECT_EQ(provider->requests().size(), 1U);
    EXPECT_EQ(kinds(), (std::vector{EntryKind::Prompt}));
}

TEST_F(AgentTest, AStopDuringARequestCancelsItAndIgnoresALaterReply) {
    auto provider = std::make_shared<ManualProvider>();
    agent.send_prompt(provider, "First");

    agent.stop();

    EXPECT_EQ(provider->cancelled, (std::vector<RequestId>{101}));
    EXPECT_EQ(kinds(), (std::vector{EntryKind::Prompt, EntryKind::Stopped}));
    EXPECT_FALSE(agent.running());

    provider->callbacks[0](calls_reply({call("c1", "add_source")}));
    EXPECT_EQ(kinds(), (std::vector{EntryKind::Prompt, EntryKind::Stopped}));
    EXPECT_TRUE(tools.calls.empty());
    EXPECT_EQ(provider->callbacks.size(), 1U);
}

TEST_F(AgentTest, AStopCancelsTheRequestSentFromInsideAReplyCallback) {
    auto provider = mock({calls_reply({call("c1", "add_source")}), ChatReply{.text = "Done"}});
    // The first reply is given inside the send of the first request; its tool makes the second one held.
    tools.on_call = [&provider] { provider->hold_replies(); };
    agent.send_prompt(provider, "First");
    ASSERT_EQ(provider->held_count(), 1U);

    agent.stop();

    EXPECT_EQ(provider->held_count(), 0U);
}

TEST_F(AgentTest, AStopWhileAResultIsAwaitedAnswersEveryCallNotDone) {
    tools.deferred = true;
    const std::vector<ToolCall> calls{call("c1", "add_source"), call("c2", "apply")};
    auto provider = mock({calls_reply(calls), ChatReply{.text = "Hello"}});

    agent.send_prompt(provider, "First");
    agent.stop();
    tools.waiting[0]("add_source done");
    EXPECT_EQ(provider->requests().size(), 1U);
    EXPECT_EQ(tools.calls.size(), 1U);

    agent.send_prompt(provider, "Second");

    ASSERT_EQ(provider->requests().size(), 2U);
    EXPECT_EQ(provider->requests()[1].messages,
              (std::vector{system_message(), user_message("First"), assistant_message("", calls),
                           tool_message("c1", "Stopped by the user"), tool_message("c2", "Stopped by the user"),
                           user_message("Second")}));
}

TEST_F(AgentTest, ANewConversationStopsTheRunningPromptAndEmptiesEverything) {
    auto provider = std::make_shared<ManualProvider>();
    agent.send_prompt(provider, "First");

    agent.new_conversation();

    EXPECT_EQ(provider->cancelled.size(), 1U);
    EXPECT_FALSE(agent.running());
    EXPECT_TRUE(agent.transcript().entries().empty());

    auto next = mock({ChatReply{.text = "Hello"}});
    agent.send_prompt(next, "Second");
    EXPECT_EQ(next->requests()[0].messages, (std::vector{system_message(), user_message("Second")}));
}

TEST_F(AgentTest, TheRunningListenerIsCalledAtEachStartAndStop) {
    std::vector<bool> states;
    agent.on_running_changed([&states](bool running) { states.push_back(running); });
    auto provider = mock({ChatReply{.text = "Done"}, ChatReply{.text = "Hello"}});
    provider->hold_replies();

    agent.send_prompt(provider, "First");
    provider->release_next();
    agent.send_prompt(provider, "Second");
    agent.stop();

    EXPECT_EQ(states, (std::vector{true, false, true, false}));
}
