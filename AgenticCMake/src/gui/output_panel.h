#pragma once

#include <optional>
#include <string>
#include <vector>

#include <QString>
#include <QWidget>

#include "gui/fwd_decls.h"
#include "presets/preset_run_command.h"
#include "ui_output_panel.h"

namespace agentic_cmake::gui {

// What a run of a preset command printed: its command, the chunks of its standard output and error in the
// order they arrived, and its exit code once it has finished.
struct OutputLog {
    presets::PresetRunCommand command{};
    std::vector<std::string> chunks{};
    std::optional<int> exit_code{};
};

// The log of a command that has just started.
OutputLog start_output(presets::PresetRunCommand command);
// The log with one more chunk of output.
OutputLog append_output(OutputLog log, std::string chunk);
// The log of the finished command.
OutputLog finish_output(OutputLog log, int exit_code);

// The text of the log: the command line (an argument with a space quoted), then the output, then the exit
// code on its own line.
QString output_text(const OutputLog& log);

// The "Output" panel: the command line of the last preset command run, its output as it arrives, then its
// exit code.
class OutputPanel : public QWidget {
public:
    explicit OutputPanel(QWidget* parent = nullptr);

    // Clears the panel and shows the command line.
    void start(presets::PresetRunCommand command);
    // Shows a chunk of the standard output or error.
    void append(std::string chunk);
    // Shows the exit code.
    void finish(int exit_code);
    // Adds warnings of the project edits after what the panel shows.
    void add_warnings(const QString& text);

private:
    void show_log();

    Ui::OutputPanel ui_;
    OutputLog log_;
};

}  // namespace agentic_cmake::gui
