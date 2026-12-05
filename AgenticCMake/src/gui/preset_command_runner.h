#pragma once

#include <functional>
#include <memory>
#include <string>

#include "presets/preset_run_command.h"

class QProcess;

namespace agentic_cmake::gui {

// Runs one preset command at a time in the background, on the event loop of its thread: its standard output
// and error, merged, go to `on_output` as they arrive, then its exit code to `on_finished`. A command that
// cannot start gives the reason as output and the exit code -1.
class PresetCommandRunner {
public:
    using OutputCallback = std::function<void(std::string chunk)>;
    using FinishedCallback = std::function<void(int exit_code)>;

    PresetCommandRunner(OutputCallback on_output, FinishedCallback on_finished);
    PresetCommandRunner(const PresetCommandRunner&) = delete;
    PresetCommandRunner& operator=(const PresetCommandRunner&) = delete;
    PresetCommandRunner(PresetCommandRunner&&) = delete;
    PresetCommandRunner& operator=(PresetCommandRunner&&) = delete;
    // Stops the command still running.
    ~PresetCommandRunner();

    void start(const presets::PresetRunCommand& command);
    [[nodiscard]] bool running() const;

private:
    void finish(int exit_code);

    OutputCallback on_output_;
    FinishedCallback on_finished_;
    std::unique_ptr<QProcess> process_;
    bool running_ = false;
};

}  // namespace agentic_cmake::gui
