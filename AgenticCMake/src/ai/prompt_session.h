#pragma once

#include <functional>
#include <memory>
#include <string>

#include "ai/agent.h"
#include "ai/fwd_decls.h"
#include "ai/tool_runner.h"
#include "ai/transcript_model.h"
#include "settings/provider_config.h"
#include "tool/fwd_decls.h"

namespace agentic_cmake::ai {

// The prompt panel logic on the opened project: each prompt reads the provider configuration from the
// environment, makes a provider with it and runs the agent, whose tools are the tools of the catalog on the
// ProjectTools of the app. The app tells the session when a load of the project starts and ends, so that a tool
// that reconfigures (apply, configure_variables, undo, redo) gives its result only when the load ended.
class PromptSession {
public:
    using ProviderFactory =
        std::function<std::shared_ptr<LargeLanguageModelProvider>(const settings::ProviderConfig& config)>;

    // The tools and the catalog must outlive the session.
    PromptSession(tool::ProjectTools& tools, const ToolCatalog& catalog, ProviderFactory make_provider,
                  settings::EnvironmentReader read_variable = settings::read_process_environment);
    PromptSession(const PromptSession&) = delete;
    PromptSession& operator=(const PromptSession&) = delete;
    PromptSession(PromptSession&&) = delete;
    PromptSession& operator=(PromptSession&&) = delete;
    ~PromptSession() = default;

    // Sends the prompt; false, with nothing done, while a prompt runs. When a variable of the configuration is
    // missing, no provider is made and the transcript gets the prompt, then an Error entry with the refusal.
    bool send_prompt(std::string prompt);
    void stop();
    void new_conversation();
    [[nodiscard]] bool running() const;
    void on_running_changed(Agent::RunningListener listener);

    // A load of the project started: the app calls it where its reconfigure callback starts the load.
    void load_started();
    // A load of the project ended with this outcome; a project opened starts a new conversation.
    void load_ended(tool::LoadKind kind, const ToolRunner::LoadOutcome& outcome);

    [[nodiscard]] const Transcript& transcript() const;
    // The model of the transcript, which the prompt panel shows.
    [[nodiscard]] TranscriptModel& transcript_model();

private:
    tool::ProjectTools& tools_;
    const ToolCatalog& catalog_;
    ProviderFactory make_provider_;
    settings::EnvironmentReader read_variable_;
    ToolRunner runner_;
    Agent agent_;
    TranscriptModel transcript_model_;
};

}  // namespace agentic_cmake::ai
