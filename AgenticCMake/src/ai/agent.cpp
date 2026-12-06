#include "ai/agent.h"

#include <QCoreApplication>
#include <QString>

#include <utility>

#include "ai/large_language_model_provider.h"

namespace agentic_cmake::ai {

namespace {

// The tool messages sent to the model are not translated.
const std::string StoppedByTheUser = "Stopped by the user";

std::string too_many_requests_message() {
    return QCoreApplication::translate("Agent", "Stopped after %1 requests").arg(Agent::MaxRequests).toStdString();
}

ChatMessage tool_message(const ToolCall& call, std::string content) {
    return ChatMessage{.role = Role::Tool, .content = std::move(content), .tool_call_id = call.id};
}

}  // namespace

Agent::Agent(std::string system_prompt, std::vector<ToolDefinition> tools, ToolCallback run_tool)
    : system_prompt_(std::move(system_prompt)), tools_(std::move(tools)), run_tool_(std::move(run_tool)) {}

bool Agent::send_prompt(std::shared_ptr<LargeLanguageModelProvider> provider, std::string prompt) {
    if (running_) {
        return false;
    }
    provider_ = std::move(provider);
    ++run_;
    request_count_ = 0;
    set_running(true);
    transcript_.add(TranscriptEntry{.kind = EntryKind::Prompt, .text = prompt});
    messages_.push_back(ChatMessage{.role = Role::User, .content = std::move(prompt)});
    send_request();
    return true;
}

void Agent::stop() {
    if (!running_) {
        return;
    }
    ++run_;
    if (reply_pending_ && awaited_request_) {
        provider_->cancel(*awaited_request_);
    }
    reply_pending_ = false;
    awaited_request_.reset();
    if (awaiting_tool_) {
        awaiting_tool_ = false;
        answer_calls_not_done(StoppedByTheUser);
    }
    finish(TranscriptEntry{.kind = EntryKind::Stopped});
}

void Agent::new_conversation() {
    stop();
    messages_.clear();
    transcript_.clear();
}

bool Agent::running() const { return running_; }

void Agent::on_running_changed(RunningListener listener) { running_listeners_.push_back(std::move(listener)); }

const Transcript& Agent::transcript() const { return transcript_; }

Transcript& Agent::transcript() { return transcript_; }

// The provider may give the reply before send returns, and this reply may send the next request:
// the id of this request is kept only when its reply is still awaited.
void Agent::send_request() {
    if (request_count_ == MaxRequests) {
        finish(TranscriptEntry{.kind = EntryKind::Error, .text = too_many_requests_message()});
        return;
    }
    const int number = ++request_count_;
    const std::size_t run = run_;
    ChatRequest request{.messages = {ChatMessage{.role = Role::System, .content = system_prompt_}}, .tools = tools_};
    request.messages.insert(request.messages.end(), messages_.begin(), messages_.end());
    reply_pending_ = true;
    awaited_request_.reset();
    const RequestId id = provider_->send(request, [this, run, number](ChatResult result) {
        if (run != run_ || number != request_count_ || !reply_pending_) {
            return;
        }
        reply_pending_ = false;
        awaited_request_.reset();
        on_reply(std::move(result));
    });
    if (run == run_ && number == request_count_ && reply_pending_) {
        awaited_request_ = id;
    }
}

void Agent::on_reply(ChatResult result) {
    if (!result) {
        finish(TranscriptEntry{.kind = EntryKind::Error, .text = result.error()});
        return;
    }
    messages_.push_back(ChatMessage{.role = Role::Assistant, .content = result->text, .tool_calls = result->tool_calls});
    if (!result->text.empty()) {
        transcript_.add(TranscriptEntry{.kind = EntryKind::Reply, .text = result->text});
    }
    if (result->tool_calls.empty()) {
        finish(std::nullopt);
        return;
    }
    calls_ = std::move(result->tool_calls);
    next_call_ = 0;
    run_next_tool();
}

void Agent::run_next_tool() {
    if (next_call_ == calls_.size()) {
        send_request();
        return;
    }
    const ToolCall call = calls_[next_call_];
    transcript_.add(TranscriptEntry{.kind = EntryKind::ToolCall, .text = call.arguments, .tool_name = call.name});
    awaiting_tool_ = true;
    run_tool_(call, [this, run = run_, index = next_call_](ToolResult result) {
        if (run != run_ || index != next_call_ || !awaiting_tool_) {
            return;
        }
        on_tool_result(std::move(result));
    });
}

void Agent::on_tool_result(ToolResult result) {
    awaiting_tool_ = false;
    const std::string text = result ? *result : result.error();
    messages_.push_back(tool_message(calls_[next_call_], result ? text : "Error: " + text));
    transcript_.add(TranscriptEntry{.kind = EntryKind::ToolResult, .text = text, .refused = !result});
    ++next_call_;
    run_next_tool();
}

void Agent::answer_calls_not_done(const std::string& content) {
    for (; next_call_ < calls_.size(); ++next_call_) {
        messages_.push_back(tool_message(calls_[next_call_], content));
    }
}

void Agent::finish(std::optional<TranscriptEntry> last_entry) {
    if (last_entry) {
        transcript_.add(std::move(*last_entry));
    }
    set_running(false);
}

void Agent::set_running(bool running) {
    running_ = running;
    for (const RunningListener& listener : running_listeners_) {
        listener(running);
    }
}

}  // namespace agentic_cmake::ai
