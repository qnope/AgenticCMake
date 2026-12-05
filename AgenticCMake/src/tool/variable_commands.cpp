#include "tool/variable_commands.h"

#include <utility>

#include <QCoreApplication>
#include <QString>

namespace agentic_cmake::tool {

SetVariableCommand::SetVariableCommand(VariableEditing& editing, std::string name, std::string old_value,
                                       std::string new_value)
    : editing_(editing), name_(std::move(name)), old_value_(std::move(old_value)), new_value_(std::move(new_value)) {}

void SetVariableCommand::redo() { editing_.apply_edit(name_, new_value_, true); }

void SetVariableCommand::undo() { editing_.apply_edit(name_, old_value_, false); }

std::string SetVariableCommand::text() const {
    return QCoreApplication::translate("VariableCommands", "Set %1")
        .arg(QString::fromStdString(name_))
        .toStdString();
}

ConfigureVariablesCommand::ConfigureVariablesCommand(VariableEditing& editing, std::vector<cmake::CacheEntry> changes,
                                                     std::vector<cmake::CacheEntry> before,
                                                     VariableEditing::ConfigureFunction run)
    : editing_(editing), changes_(std::move(changes)), before_(std::move(before)), run_(std::move(run)) {}

void ConfigureVariablesCommand::redo() {
    pending_edits_ = editing_.forget_pending_edits();
    run_(changes_);
}

// The changes are pending again before the reconfigure, whose reload may come at once.
void ConfigureVariablesCommand::undo() {
    editing_.restore_pending(changes_, before_, pending_edits_);
    run_(before_);
}

std::string ConfigureVariablesCommand::text() const {
    return QCoreApplication::translate("VariableCommands", "Configure").toStdString();
}

}  // namespace agentic_cmake::tool
