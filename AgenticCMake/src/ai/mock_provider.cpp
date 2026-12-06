#include "ai/mock_provider.h"

#include <algorithm>
#include <utility>

namespace agentic_cmake::ai {

MockProvider::MockProvider(std::vector<ChatResult> scripted_results)
    : scripted_results_(std::make_move_iterator(scripted_results.begin()),
                        std::make_move_iterator(scripted_results.end())) {}

RequestId MockProvider::send(const ChatRequest& request, ReplyCallback callback) {
    requests_.push_back(request);
    const RequestId id = next_id_++;
    ChatResult result = next_result();
    if (holds_replies_) {
        held_replies_.push_back(HeldReply{.id = id, .result = std::move(result), .callback = std::move(callback)});
    } else {
        callback(std::move(result));
    }
    return id;
}

void MockProvider::cancel(RequestId id) {
    std::erase_if(held_replies_, [id](const HeldReply& held) { return held.id == id; });
}

void MockProvider::hold_replies() { holds_replies_ = true; }

void MockProvider::release_next() {
    if (held_replies_.empty()) {
        return;
    }
    HeldReply held = std::move(held_replies_.front());
    held_replies_.pop_front();
    held.callback(std::move(held.result));
}

std::size_t MockProvider::held_count() const { return held_replies_.size(); }

const std::vector<ChatRequest>& MockProvider::requests() const { return requests_; }

ChatResult MockProvider::next_result() {
    if (scripted_results_.empty()) {
        return std::unexpected{std::string{"No scripted reply"}};
    }
    ChatResult result = std::move(scripted_results_.front());
    scripted_results_.pop_front();
    return result;
}

}  // namespace agentic_cmake::ai
