#include "gui/preset_command_runner.h"

#include <utility>

#include <QProcess>
#include <QString>
#include <QStringList>

namespace agentic_cmake::gui {

PresetCommandRunner::PresetCommandRunner(OutputCallback on_output, FinishedCallback on_finished)
    : on_output_{std::move(on_output)}, on_finished_{std::move(on_finished)}, process_{std::make_unique<QProcess>()} {
    process_->setProcessChannelMode(QProcess::MergedChannels);
    QObject::connect(process_.get(), &QProcess::readyReadStandardOutput, process_.get(),
                     [this] { on_output_(process_->readAllStandardOutput().toStdString()); });
    QObject::connect(process_.get(), &QProcess::finished, process_.get(),
                     [this](int exit_code, QProcess::ExitStatus status) {
                         finish(status == QProcess::NormalExit ? exit_code : -1);
                     });
    QObject::connect(process_.get(), &QProcess::errorOccurred, process_.get(), [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            on_output_(process_->errorString().toStdString() + "\n");
            finish(-1);
        }
    });
}

PresetCommandRunner::~PresetCommandRunner() {
    process_->disconnect();
    if (process_->state() != QProcess::NotRunning) {
        process_->kill();
        process_->waitForFinished();
    }
}

void PresetCommandRunner::start(const presets::PresetRunCommand& command) {
    if (running_) {
        return;
    }
    QStringList arguments;
    for (const auto& argument : command.arguments) {
        arguments.append(QString::fromStdString(argument));
    }
    running_ = true;
    process_->setWorkingDirectory(QString::fromStdString(command.working_folder.string()));
    process_->start(QString::fromStdString(command.program), arguments);
}

bool PresetCommandRunner::running() const { return running_; }

void PresetCommandRunner::finish(int exit_code) {
    if (!running_) {
        return;
    }
    running_ = false;
    on_finished_(exit_code);
}

}  // namespace agentic_cmake::gui
