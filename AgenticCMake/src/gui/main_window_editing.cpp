// The part of MainWindow that creates and edits the project: File > New project…, the command stack, the edit
// session, Edit > Undo and Redo, the context menu of the tree and "Apply".
#include "gui/main_window.h"

#include <utility>

#include <QAction>
#include <QCoreApplication>

#include "gui/dependency_graph_panel.h"
#include "gui/edit_actions.h"
#include "gui/new_project_dialog.h"
#include "gui/new_target_dialog.h"
#include "gui/project_tree_panel.h"
#include "gui/target_details_panel.h"
#include "gui/variables_panel.h"
#include "tool/apply_command.h"
#include "tool/target_structure_edits.h"

namespace agentic_cmake::gui {

namespace {

QString editing_tr(const char* text) { return QCoreApplication::translate("MainWindow", text); }

}  // namespace

std::expected<ProjectFolders, std::string> create_new_project(std::string_view name,
                                                              const std::filesystem::path& parent,
                                                              const NewProjectWriter& write) {
    if (auto written = write(name, parent); !written) {
        return std::unexpected(std::move(written.error()));
    }
    return ProjectFolders{.source = parent / name, .build = std::nullopt};
}

QString new_project_error_text(const std::filesystem::path& folder, const std::string& error) {
    return editing_tr("Cannot create the project in %1:\n\n%2")
        .arg(QString::fromStdString(folder.string()), QString::fromStdString(error));
}

void MainWindow::ask_new_project() {
    NewProjectDialog dialog(this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    const auto folders = create_new_project(dialog.name(), dialog.parent_folder());
    if (!folders) {
        show_message(QMessageBox::Critical, editing_tr("Cannot create project"),
                     new_project_error_text(dialog.parent_folder() / dialog.name(), folders.error()));
        return;
    }
    open_project(folders->source, folders->build);
}

void MainWindow::connect_editing() {
    editing_.stack().add_listener([this] { update_edit_actions(); });
    connect(ui_.action_undo, &QAction::triggered, this, [this] { editing_.stack().undo(); });
    connect(ui_.action_redo, &QAction::triggered, this, [this] { editing_.stack().redo(); });
    variables_panel_->on_edit(
        [this](const std::string& name, const std::string& value) { (void)variables_.set_variable(name, value); });
    variables_panel_->on_configure([this] { variables_.configure_variables(); });
    variables_panel_->on_cancel([this] { variables_.cancel(); });
    variables_.add_listener([this] { variables_panel_->show_pending(variables_.changes()); });
    target_panel_->on_apply([this] { apply(); });
    tree_panel_->on_action([this](TreeAction action, const std::string& value) { tree_action(action, value); });
    update_edit_actions();
}

void MainWindow::update_edit_actions() {
    const auto actions = edit_actions(editing_.stack(), read_only_);
    ui_.action_undo->setText(actions.undo_text);
    ui_.action_undo->setEnabled(actions.undo_enabled);
    ui_.action_redo->setText(actions.redo_text);
    ui_.action_redo->setEnabled(actions.redo_enabled);
}

// The Target panel leaves the previous project before the tree shows the new one: nothing is selected in it.
void MainWindow::show_loaded(tool::LoadKind kind, const std::filesystem::path& tree_folder) {
    tree_folder_ = tree_folder;
    const bool started = editing_.loaded(kind, project_, source_, read_only_);
    tree_panel_->set_read_only(read_only_);
    target_panel_->set_read_only(read_only_);
    update_edit_actions();
    if (started) {
        editing_.session()->add_listener([this] { show_pending(); });
        target_panel_->show_session(*editing_.session());
    } else if (editing_.session() == nullptr) {
        target_panel_->show_project(project_);
    }
    show_pending();
    graph_panel_->fit_graph();
}

void MainWindow::show_pending() {
    const auto* session = editing_.session();
    const auto& project = session != nullptr ? session->pending().project : project_;
    const auto changed = session != nullptr ? session->pending().changed_targets : model::ChangedTargets{};
    tree_panel_->show_project(project, tree_folder_, changed);
    graph_panel_->show_project(project, changed);
}

void MainWindow::show_variables(tool::LoadKind kind, const std::vector<cmake::CacheEntry>& entries) {
    if (kind == tool::LoadKind::Open) {
        variables_.discard_variables();
    }
    variables_panel_->show_entries(entries);
    variables_.set_entries(entries);
    variables_panel_->set_read_only(read_only_);
}

// The reconfigure runs in the background like "Configure"; its errors are shown when it ends.
void MainWindow::apply() {
    auto* session = editing_.session();
    if (session == nullptr || read_only_) {
        return;
    }
    const auto report = [this](const std::string& error) {
        show_message(QMessageBox::Critical, editing_tr("Cannot apply the edits"), QString::fromStdString(error));
    };
    const auto reconfigure_in_background = [this]() -> std::expected<void, std::string> {
        reconfigure({});
        return {};
    };
    if (auto applied = tool::apply_edits(*session, reconfigure_in_background, report); !applied) {
        report(applied.error());
    }
}

void MainWindow::tree_action(TreeAction action, const std::string& value) {
    auto* session = editing_.session();
    if (session == nullptr || read_only_) {
        return;
    }
    const auto done = action == TreeAction::NewTarget
                          ? ask_new_target(*session, value)
                          : session->push_edit(editing_tr("Delete target").toStdString(),
                                               [&](const model::PendingProject& pending) {
                                                   return tool::delete_target(pending, value);
                                               });
    if (!done) {
        show_message(QMessageBox::Critical, editing_tr("Cannot edit the project"),
                     QString::fromStdString(done.error()));
    }
}

std::expected<void, std::string> MainWindow::ask_new_target(tool::EditSession& session,
                                                            const std::string& directory) {
    const auto index = model::directory_index(session.pending().project, directory);
    if (!index) {
        return {};
    }
    NewTargetDialog dialog(session.pending(), *index, this);
    if (dialog.exec() != QDialog::Accepted) {
        return {};
    }
    const auto request = dialog.request();
    return session.push_edit(editing_tr("New target").toStdString(), [&](const model::PendingProject& pending) {
        return tool::create_target(pending, request);
    });
}

}  // namespace agentic_cmake::gui
