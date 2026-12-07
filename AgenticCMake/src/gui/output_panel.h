#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <QString>

#include "cmake/fwd_decls.h"
#include "gui/fwd_decls.h"
#include "presets/preset_run_command.h"

namespace agentic_cmake::gui {

// What a run of a preset command or a configure printed: its command, the chunks of its standard output and
// error in the order they arrived, its exit code once it has finished, then the warnings of the project edits
// made since it started.
struct OutputLog {
    presets::PresetRunCommand command{};
    std::vector<std::string> chunks{};
    std::optional<int> exit_code{};
    std::string warnings{};
};

// The log of a command that has just started.
OutputLog start_output(presets::PresetRunCommand command);
// The log with one more chunk of output.
OutputLog append_output(OutputLog log, std::string chunk);
// The log of the finished command.
OutputLog finish_output(OutputLog log, int exit_code);
// The log of a configure: its command, then its whole output.
OutputLog configure_output(const cmake::ConfigureCommand& command, std::string output);
// The log with the warnings of project edits added after it.
OutputLog append_warnings(OutputLog log, std::string_view warnings);

// The text of the log: the command line (an argument with a space quoted), then the output, then the exit
// code on its own line, then the warnings.
QString output_text(const OutputLog& log);

}  // namespace agentic_cmake::gui
