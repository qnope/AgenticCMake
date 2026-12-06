#include <gtest/gtest.h>

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "ai/agent.h"
#include "ai/chat.h"
#include "ai/large_language_model_provider.h"
#include "ai/transcript.h"

using namespace agentic_cmake::ai;

namespace {

// A provider that answers each request at once with one tool call, and only counts the requests.
struct EndlessProvider final : LargeLanguageModelProvider {
    std::size_t sent = 0;

    RequestId send(const ChatRequest&, ReplyCallback callback) override {
        ++sent;
        callback(ChatReply{.tool_calls = {ToolCall{.id = "c" + std::to_string(sent), .name = "add_source"}}});
        return sent;
    }
    void cancel(RequestId) override {}
};

Agent::ToolCallback tool_done() {
    return [](const ToolCall& call, Agent::ToolResultCallback on_result) { on_result(call.name + " done"); };
}

}  // namespace

TEST(AgentSlow, StopsAfterFiftyRequestsForOnePrompt) {
    Agent agent{"You edit CMake projects.", {ToolDefinition{.name = "add_source"}}, tool_done()};
    auto provider = std::make_shared<EndlessProvider>();

    agent.send_prompt(provider, "Loop");

    EXPECT_EQ(provider->sent, 50U);
    EXPECT_EQ(agent.transcript().entries().back(),
              (TranscriptEntry{.kind = EntryKind::Error, .text = "Stopped after 50 requests"}));
    EXPECT_FALSE(agent.running());
}
