// The part of MainWindow that lets the model of the prompt panel edit the project: the provider of its session, the
// loads of the project it is told of, and the "Prompt" dock.
#include "gui/main_window.h"

#include <memory>

#include "ai/openai_provider.h"
#include "gui/prompt_panel.h"

namespace agentic_cmake::gui {

ai::PromptSession::ProviderFactory prompt_provider_factory() {
    return [](const settings::ProviderConfig& config) -> std::shared_ptr<ai::LargeLanguageModelProvider> {
        return std::make_shared<ai::OpenAiProvider>(config);
    };
}

void start_load(ai::PromptSession& session, const std::function<void()>& start) {
    session.load_started();
    start();
}

void end_load(ai::PromptSession& session, tool::LoadKind kind, const LoadResult& result) {
    session.load_ended(kind, result ? ai::ToolRunner::LoadOutcome{} : std::unexpected{result.error().message});
}

// The prompt shares the bottom area with the panel "Configuration and output", which shows the warnings and stays
// raised.
void MainWindow::place_prompt_panel() {
    ui_.prompt_dock->setWidget(new PromptPanel(prompt_session_));
    tabifyDockWidget(ui_.configuration_dock, ui_.prompt_dock);
    ui_.configuration_dock->raise();
}

}  // namespace agentic_cmake::gui
