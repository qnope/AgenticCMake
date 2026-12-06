#pragma once

#include <cstddef>
#include <deque>
#include <vector>

#include "ai/chat.h"
#include "ai/large_language_model_provider.h"

namespace agentic_cmake::ai {

// A provider for the tests: each request gets the next scripted result, or the error
// `No scripted reply` when none is left, and the mock keeps every request it got.
// By default the callback is called before send returns; once hold_replies is called, each reply
// waits until release_next gives it.
class MockProvider final : public LargeLanguageModelProvider {
public:
    explicit MockProvider(std::vector<ChatResult> scripted_results = {});

    RequestId send(const ChatRequest& request, ReplyCallback callback) override;
    void cancel(RequestId id) override;

    void hold_replies();
    // Gives the oldest held reply that is not cancelled, if any.
    void release_next();
    std::size_t held_count() const;

    const std::vector<ChatRequest>& requests() const;

private:
    struct HeldReply {
        RequestId id;
        ChatResult result;
        ReplyCallback callback;
    };

    ChatResult next_result();

    std::deque<ChatResult> scripted_results_;
    std::deque<HeldReply> held_replies_;
    std::vector<ChatRequest> requests_;
    RequestId next_id_ = 1;
    bool holds_replies_ = false;
};

}  // namespace agentic_cmake::ai
