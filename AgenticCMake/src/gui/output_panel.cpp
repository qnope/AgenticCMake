#include "gui/output_panel.h"

#include <utility>

#include <QCoreApplication>

#include "cmake/configure_command.h"

namespace agentic_cmake::gui {

namespace {

std::string quoted_if_spaced(const std::string& argument) {
    return argument.contains(' ') ? '"' + argument + '"' : argument;
}

std::string command_line(const presets::PresetRunCommand& command) {
    std::string line = quoted_if_spaced(command.program);
    for (const auto& argument : command.arguments) {
        line += ' ' + quoted_if_spaced(argument);
    }
    return line;
}

}  // namespace

OutputLog start_output(presets::PresetRunCommand command) { return {.command = std::move(command)}; }

OutputLog append_output(OutputLog log, std::string chunk) {
    log.chunks.push_back(std::move(chunk));
    return log;
}

OutputLog finish_output(OutputLog log, int exit_code) {
    log.exit_code = exit_code;
    return log;
}

OutputLog configure_output(const cmake::ConfigureCommand& command, std::string output) {
    return {.command = {.program = command.program,
                        .arguments = command.arguments,
                        .working_folder = command.working_folder.value_or(std::filesystem::path{})},
            .chunks = {std::move(output)}};
}

OutputLog append_warnings(OutputLog log, std::string_view warnings) {
    log.warnings += warnings;
    return log;
}

QString output_text(const OutputLog& log) {
    QString text = QString::fromStdString(command_line(log.command)) + '\n';
    for (const auto& chunk : log.chunks) {
        text += QString::fromStdString(chunk);
    }
    if (log.exit_code) {
        if (!text.endsWith('\n')) {
            text += '\n';
        }
        text += QCoreApplication::translate("OutputPanel", "Exit code: %1").arg(*log.exit_code) + '\n';
    }
    return text + QString::fromStdString(log.warnings);
}

}  // namespace agentic_cmake::gui
