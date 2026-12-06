#include "ai/prompt_session.h"

#include <utility>

#include "ai/chat.h"
#include "ai/system_prompt.h"
#include "ai/tool_catalog.h"
#include "ai/transcript.h"
#include "tool/project_tools.h"

namespace agentic_cmake::ai {

PromptSession::PromptSession(tool::ProjectTools& tools, const ToolCatalog& catalog, ProviderFactory make_provider,
                             settings::EnvironmentReader read_variable)
    : tools_{tools},
      catalog_{catalog},
      make_provider_{std::move(make_provider)},
      read_variable_{std::move(read_variable)},
      agent_{system_prompt(), catalog.definitions(),
             [this](const ToolCall& call, Agent::ToolResultCallback on_result) {
                 runner_.run([this, &call] { return catalog_.call(call.name, tools_, call.arguments); },
                             std::move(on_result));
             }},
      transcript_model_{agent_.transcript()} {}

bool PromptSession::send_prompt(std::string prompt) {
    if (agent_.running()) {
        return false;
    }
    const auto config = settings::read_provider_config(read_variable_);
    if (!config) {
        agent_.transcript().add({.kind = EntryKind::Prompt, .text = std::move(prompt)});
        agent_.transcript().add({.kind = EntryKind::Error, .text = config.error()});
        return true;
    }
    return agent_.send_prompt(make_provider_(*config), std::move(prompt));
}

void PromptSession::stop() { agent_.stop(); }

void PromptSession::new_conversation() { agent_.new_conversation(); }

bool PromptSession::running() const { return agent_.running(); }

void PromptSession::on_running_changed(Agent::RunningListener listener) {
    agent_.on_running_changed(std::move(listener));
}

void PromptSession::load_started() { runner_.load_started(); }

void PromptSession::load_ended(tool::LoadKind kind, const ToolRunner::LoadOutcome& outcome) {
    runner_.load_ended(outcome);
    if (kind == tool::LoadKind::Open && outcome) {
        agent_.new_conversation();
    }
}

const Transcript& PromptSession::transcript() const { return agent_.transcript(); }

TranscriptModel& PromptSession::transcript_model() { return transcript_model_; }

}  // namespace agentic_cmake::ai
