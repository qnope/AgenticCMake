#pragma once

#include <cstddef>
#include <expected>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "ai/chat.h"
#include "ai/fwd_decls.h"
#include "ai/transcript.h"

namespace agentic_cmake::ai {

// The agent loop: it sends the conversation to the provider, runs the tool calls of each reply, one
// after the other, sends their results, and loops until a reply has no tool call, or after
// MaxRequests requests for one prompt. The conversation is kept for the next prompt.
class Agent {
public:
    // The result text of a tool, or its refusal.
    using ToolResult = std::expected<std::string, std::string>;
    using ToolResultCallback = std::function<void(ToolResult)>;
    // Runs one call and gives its result to the callback, once, at once or later.
    using ToolCallback = std::function<void(const ToolCall&, ToolResultCallback)>;
    using RunningListener = std::function<void(bool running)>;

    static constexpr int MaxRequests = 50;

    Agent(std::string system_prompt, std::vector<ToolDefinition> tools, ToolCallback run_tool);
    Agent(const Agent&) = delete;
    Agent& operator=(const Agent&) = delete;
    Agent(Agent&&) = delete;
    Agent& operator=(Agent&&) = delete;
    ~Agent() = default;

    // Sends the prompt through the provider; false, with nothing done, while a prompt runs.
    bool send_prompt(std::shared_ptr<LargeLanguageModelProvider> provider, std::string prompt);
    // Stops the running prompt: its request is cancelled, or the calls not done get a tool message.
    void stop();
    // Stops the running prompt, then empties the messages and the transcript.
    void new_conversation();

    bool running() const;
    // The listener is called each time the agent starts or stops running.
    void on_running_changed(RunningListener listener);

    const Transcript& transcript() const;
    Transcript& transcript();

private:
    void send_request();
    void on_reply(ChatResult result);
    void run_next_tool();
    void on_tool_result(ToolResult result);
    void answer_calls_not_done(const std::string& content);
    void finish(std::optional<TranscriptEntry> last_entry);
    void set_running(bool running);

    std::string system_prompt_;
    std::vector<ToolDefinition> tools_;
    ToolCallback run_tool_;
    std::shared_ptr<LargeLanguageModelProvider> provider_;
    std::vector<ChatMessage> messages_;
    Transcript transcript_;
    std::vector<RunningListener> running_listeners_;

    bool running_ = false;
    // Changes at each prompt and each stop: a callback of an older run is ignored.
    std::size_t run_ = 0;
    int request_count_ = 0;
    bool reply_pending_ = false;
    std::optional<RequestId> awaited_request_;
    std::vector<ToolCall> calls_;
    std::size_t next_call_ = 0;
    bool awaiting_tool_ = false;
};

}  // namespace agentic_cmake::ai
