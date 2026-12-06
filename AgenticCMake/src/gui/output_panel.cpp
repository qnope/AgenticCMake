#include "gui/output_panel.h"

#include <utility>

#include <QCoreApplication>
#include <QPlainTextEdit>
#include <QScrollBar>
#include <QTextCursor>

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
    return text;
}

OutputPanel::OutputPanel(QWidget* parent) : QWidget(parent) { ui_.setupUi(this); }

void OutputPanel::start(presets::PresetRunCommand command) {
    log_ = start_output(std::move(command));
    show_log();
}

void OutputPanel::append(std::string chunk) {
    log_ = append_output(std::move(log_), std::move(chunk));
    show_log();
}

void OutputPanel::finish(int exit_code) {
    log_ = finish_output(std::move(log_), exit_code);
    show_log();
}

void OutputPanel::add_warnings(const QString& text) {
    auto* scroll = ui_.text->verticalScrollBar();
    ui_.text->moveCursor(QTextCursor::End);
    ui_.text->insertPlainText(text);
    scroll->setValue(scroll->maximum());
}

void OutputPanel::show_log() {
    ui_.text->setPlainText(output_text(log_));
    auto* scroll = ui_.text->verticalScrollBar();
    scroll->setValue(scroll->maximum());
}

}  // namespace agentic_cmake::gui
