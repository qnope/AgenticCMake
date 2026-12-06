// The part of VariablesPanel that creates, edits and deletes the declared options through the tools.
#include "gui/variables_panel.h"

#include <algorithm>
#include <utility>

#include <QCoreApplication>
#include <QMessageBox>
#include <QPushButton>
#include <QStringList>
#include <QTableView>

#include "cmake/option_edit.h"
#include "gui/option_dialog.h"
#include "loader/static_options.h"
#include "model/option_rows.h"
#include "model/pending_project.h"
#include "tool/project_tools.h"

namespace agentic_cmake::gui {

OptionButtons option_buttons(const std::optional<model::OptionRow>& selected, bool read_only) {
    if (read_only) {
        return {};
    }
    const bool editable = selected && selected->option && selected->editable;
    return {.create = true, .edit = editable, .remove = editable};
}

std::optional<QString> confirmation_text(const std::vector<std::string>& report) {
    if (report.empty()) {
        return std::nullopt;
    }
    QStringList lines;
    for (const auto& line : report) {
        lines.append(QString::fromStdString(line));
    }
    return QCoreApplication::translate("VariablesPanel", "This change also affects:\n\n%1\n\nContinue?")
        .arg(lines.join(u'\n'));
}

std::vector<std::string> edit_usage_report(const model::PendingProject& pending, std::string_view name,
                                           const cmake::OptionCall& request,
                                           const std::vector<tool::LockedUse>& locked_uses) {
    if (request.name == name) {
        return {};
    }
    return tool::rename_usage_report(pending, name, request.name, locked_uses);
}

OptionLockedUses option_locked_uses(const loader::FileTexts& texts, const model::Project& project) {
    std::vector<loader::ListFile> files;
    for (const auto& [path, text] : texts) {
        files.push_back({.path = path, .text = text});
    }
    cmake::OptionNames names;
    for (const auto& option : project.options()) {
        names.insert(option.name);
    }
    OptionLockedUses uses;
    for (const auto& option : project.options()) {
        auto& option_uses = uses[option.name];
        for (const auto& use : loader::locked_option_uses(files, option, names)) {
            option_uses.push_back({.file = use.file, .line = use.line});
        }
    }
    return uses;
}

void VariablesPanel::show_tools(tool::ProjectTools& tools) {
    tools_ = &tools;
    update_option_buttons();
}

void VariablesPanel::show_options(std::vector<model::DeclaredOption> options) {
    options_ = std::move(options);
    update_option_buttons();
}

void VariablesPanel::show_locked_uses(OptionLockedUses locked_uses) { locked_uses_ = std::move(locked_uses); }

void VariablesPanel::update_option_buttons() const {
    const auto current = ui_.table->currentIndex();
    std::optional<model::OptionRow> row;
    if (current.isValid()) {
        row = model::option_rows({model_.row(current.row())}, options_).front();
    }
    const bool editable = tools_ != nullptr && tools_->session() != nullptr && !model_.is_read_only();
    const auto buttons = option_buttons(row, !editable);
    ui_.new_option->setEnabled(buttons.create);
    ui_.edit_option->setEnabled(buttons.edit);
    ui_.delete_option->setEnabled(buttons.remove);
}

std::optional<model::DeclaredOption> VariablesPanel::current_option() const {
    const auto current = ui_.table->currentIndex();
    if (!current.isValid()) {
        return std::nullopt;
    }
    const auto& name = model_.row(current.row()).name;
    const auto found = std::ranges::find(options_, name, &model::DeclaredOption::name);
    return found == options_.end() ? std::nullopt : std::optional{*found};
}

std::optional<model::PendingProject> VariablesPanel::pending_project() const {
    if (tools_ == nullptr) {
        return std::nullopt;
    }
    auto pending = tools_->project();
    return pending ? std::optional{std::move(*pending)} : std::nullopt;
}

std::vector<tool::LockedUse> VariablesPanel::locked_uses_of(std::string_view name) const {
    const auto found = locked_uses_.find(name);
    return found == locked_uses_.end() ? std::vector<tool::LockedUse>{} : found->second;
}

void VariablesPanel::create_option() {
    const auto pending = pending_project();
    if (!pending) {
        return;
    }
    OptionDialog dialog(*pending, this);
    if (dialog.exec() == QDialog::Accepted) {
        show_result(tools_->create_option(dialog.request()));
    }
}

void VariablesPanel::edit_option() {
    const auto option = current_option();
    const auto pending = pending_project();
    if (!option || !pending) {
        return;
    }
    OptionDialog dialog(*pending, *option, this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    const auto request = dialog.request();
    if (confirmed(tr("Rename option"),
                  edit_usage_report(*pending, option->name, request, locked_uses_of(option->name)))) {
        show_result(tools_->edit_option(option->name, request));
    }
}

void VariablesPanel::delete_option() {
    const auto option = current_option();
    const auto pending = pending_project();
    if (!option || !pending) {
        return;
    }
    if (confirmed(tr("Delete option"),
                  tool::delete_usage_report(*pending, option->name, locked_uses_of(option->name)))) {
        show_result(tools_->delete_option(option->name));
    }
}

bool VariablesPanel::confirmed(const QString& title, const std::vector<std::string>& report) {
    const auto text = confirmation_text(report);
    return !text || QMessageBox::question(this, title, *text, QMessageBox::Ok | QMessageBox::Cancel,
                                          QMessageBox::Cancel) == QMessageBox::Ok;
}

void VariablesPanel::show_result(const std::expected<void, std::string>& done) {
    if (!done) {
        QMessageBox::warning(this, tr("Cannot edit the option"), QString::fromStdString(done.error()));
    }
    update_option_buttons();
}

}  // namespace agentic_cmake::gui
