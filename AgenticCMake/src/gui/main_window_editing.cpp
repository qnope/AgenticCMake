// The part of MainWindow that creates and edits the project, each edit through its ProjectTools: File > New
// project…, Edit > Undo and Redo, the Qt menu, the context menu of the tree, the Target panel, the variables and
// "Apply".
#include "gui/main_window.h"

#include <array>
#include <ranges>
#include <utility>

#include <QAction>
#include <QCoreApplication>

#include "gui/dependency_graph_panel.h"
#include "gui/edit_actions.h"
#include "gui/namespace_dialog.h"
#include "gui/new_project_dialog.h"
#include "gui/new_target_dialog.h"
#include "gui/configuration_panel.h"
#include "gui/presets_controller.h"
#include "gui/project_tree_panel.h"
#include "gui/target_details_panel.h"
#include "gui/value_condition_dialog.h"
#include "gui/variables_panel.h"

namespace agentic_cmake::gui {

namespace {

QString editing_tr(const char* text) { return QCoreApplication::translate("MainWindow", text); }

// The move of a target or a folder that a drop in the project tree asks.
tool::ProjectTools::Done move_node(tool::ProjectTools& tools, const TreeRequest& request) {
    return request.action == TreeAction::MoveTarget ? tools.move_target(request.value, request.destination)
                                                    : tools.move_folder(request.value, request.destination);
}

bool is_move(TreeAction action) { return action == TreeAction::MoveTarget || action == TreeAction::MoveFolder; }

}  // namespace

NewProjectWriter new_project_writer(tool::ProjectTools& tools) {
    return [&tools](std::string_view name, const std::filesystem::path& parent) -> std::expected<void, std::string> {
        return tools.new_project(name, parent).transform([](const std::filesystem::path&) {});
    };
}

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

bool add_namespace_enabled(const tool::ToolsState& state) { return state.loaded && !state.read_only; }

tool::ProjectTools::Done ask_namespace(tool::ProjectTools& tools, const NamespaceAsker& ask) {
    const auto pending = tools.project();
    if (!pending) {
        return std::unexpected{pending.error()};
    }
    const auto ns = ask(pending->project.name());
    if (!ns) {
        return {};
    }
    return tools.add_namespace(*ns);
}

QString add_namespace_error_title() { return editing_tr("Cannot add the namespace"); }

void MainWindow::ask_new_project() {
    NewProjectDialog dialog(this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    const auto folders = create_new_project(dialog.name(), dialog.parent_folder(), new_project_writer(tools_));
    if (!folders) {
        show_message(QMessageBox::Critical, editing_tr("Cannot create project"),
                     new_project_error_text(dialog.parent_folder() / dialog.name(), folders.error()));
        return;
    }
    open_project(folders->source, folders->build);
}

// The reconfigure runs in the background like "Configure"; its errors are shown when it ends.
tool::ProjectToolsCallbacks MainWindow::tools_callbacks() {
    return {.reconfigure = [this](const std::vector<cmake::CacheEntry>& changes) -> std::expected<void, std::string> {
                reconfigure(changes);
                return {};
            },
            .presets_changed =
                [this] {
                    if (presets_) {
                        presets_->presets_changed();
                    }
                },
            .error = [this](const std::string& error) {
                show_message(QMessageBox::Critical, editing_tr("Cannot edit the project"),
                             QString::fromStdString(error));
            }};
}

void MainWindow::connect_editing() {
    tools_.add_stack_listener([this] { update_edit_actions(); });
    tools_.add_pending_listener([this] { show_pending(); });
    tools_.add_variables_listener([this] { variables_panel_->show_pending(pending_values(tools_)); });
    connect(ui_.action_undo, &QAction::triggered, this,
            [this] { report(editing_tr("Cannot undo the edit"), tools_.undo()); });
    connect(ui_.action_redo, &QAction::triggered, this,
            [this] { report(editing_tr("Cannot redo the edit"), tools_.redo()); });
    connect(ui_.action_add_namespace, &QAction::triggered, this, [this] {
        report(add_namespace_error_title(),
               ask_namespace(tools_, [this](std::string_view project_name) -> std::optional<std::string> {
                   NamespaceDialog dialog(project_name, this);
                   return dialog.exec() == QDialog::Accepted ? std::optional{dialog.ns()} : std::nullopt;
               }));
    });
    variables_panel_->on_edit(variable_edit(tools_));
    variables_panel_->show_tools(tools_);
    variables_panel_->on_configure(
        [this] { report(editing_tr("Cannot configure the project"), tools_.configure_variables()); });
    variables_panel_->on_cancel([this] { report(editing_tr("Cannot edit the project"), tools_.cancel_variables()); });
    target_panel_->on_apply([this] { report(editing_tr("Cannot apply the edits"), tools_.apply()); });
    tree_panel_->on_action([this](const TreeRequest& request) {
        if (!is_move(request.action)) {
            tree_action(request.action, request.value);
        } else if (const auto moved = move_node(tools_, request); !moved) {
            configuration_panel_->add_warnings(editing_tr("Cannot move %1: %2\n")
                                            .arg(QString::fromStdString(request.value),
                                                 QString::fromStdString(moved.error())));
            ui_.configuration_dock->raise();
        }
    });
    connect_qt_menu();
    update_edit_actions();
}

std::array<QAction*, 3> MainWindow::qt_actions() const {
    return {ui_.action_automoc, ui_.action_autouic, ui_.action_autorcc};
}

void MainWindow::connect_qt_menu() {
    for (const auto& [action, entry] : std::views::zip(qt_actions(), qt_menu_actions(tools_))) {
        connect(action, &QAction::triggered, this, [this, which = entry.which](bool on) {
            if (const auto message = trigger_qt_action(tools_, which, on)) {
                show_message(QMessageBox::Critical, editing_tr("Cannot edit the project"), *message);
            }
            update_qt_menu();
        });
    }
    update_qt_menu();
}

void MainWindow::update_qt_menu() {
    for (const auto& [action, entry] : std::views::zip(qt_actions(), qt_menu_actions(tools_))) {
        action->setChecked(entry.checked);
        action->setEnabled(entry.enabled);
    }
}

void MainWindow::show_new_warnings(const std::vector<std::string>& warnings) {
    if (const auto text = new_warnings_text(shown_warnings_, warnings); !text.isEmpty()) {
        configuration_panel_->add_warnings(text);
        ui_.configuration_dock->raise();
    }
    shown_warnings_ = warnings;
}

void MainWindow::update_edit_actions() {
    const auto actions = edit_actions(tools_.state());
    ui_.action_undo->setText(actions.undo_text);
    ui_.action_undo->setEnabled(actions.undo_enabled);
    ui_.action_redo->setText(actions.redo_text);
    ui_.action_redo->setEnabled(actions.redo_enabled);
    ui_.action_add_namespace->setEnabled(add_namespace_enabled(tools_.state()));
}

// The Target panel leaves the previous project before the tree shows the new one: nothing is selected in it.
void MainWindow::show_loaded(tool::LoadKind kind, const std::filesystem::path& tree_folder,
                             const std::vector<cmake::CacheEntry>& entries, bool configure_failed) {
    tree_folder_ = tree_folder;
    tools_.loaded({.kind = kind, .project = project_, .source_folder = source_, .read_only = read_only_,
                   .cache_entries = entries, .configure_failed = configure_failed});
    tree_panel_->set_read_only(read_only_);
    target_panel_->set_read_only(read_only_);
    variables_panel_->show_locked_uses(option_locked_uses(texts_, project_));
    update_edit_actions();
    if (tools_.session() == nullptr) {
        target_panel_->show_project(project_);
    } else if (kind == tool::LoadKind::Open) {
        target_panel_->show_tools(tools_);
    }
    show_pending();
    show_variables(entries);
    graph_panel_->fit_graph();
}

void MainWindow::show_pending() {
    const auto pending = tools_.project().value_or(model::PendingProject{.project = project_});
    tree_panel_->show_project(pending.project, tree_folder_, pending.changed_targets, pending.changed_directories);
    variables_panel_->show_options(pending.project.options());
    graph_panel_->show_project(pending.project, pending.changed_targets);
    update_qt_menu();
    show_new_warnings(pending.warnings);
}

void MainWindow::show_variables(const std::vector<cmake::CacheEntry>& entries) {
    variables_panel_->show_entries(entries);
    variables_panel_->show_pending(pending_values(tools_));
    variables_panel_->set_read_only(read_only_);
}

void MainWindow::report(const QString& title, const tool::ProjectTools::Done& done) {
    if (!done) {
        show_message(QMessageBox::Critical, title, QString::fromStdString(done.error()));
    }
}

void MainWindow::tree_action(TreeAction action, const std::string& value) {
    const auto done = [&] {
        switch (action) {
            case TreeAction::NewTarget:
                return ask_new_target(value);
            case TreeAction::DeleteTarget:
                return tools_.delete_target(value);
            case TreeAction::DirectoryCondition:
                return ask_directory_condition(value);
            case TreeAction::MoveTarget:
            case TreeAction::MoveFolder:
                break;  // a drop: handled by move_node with its destination
        }
        return tool::ProjectTools::Done{};
    }();
    report(editing_tr("Cannot edit the project"), done);
}

tool::ProjectTools::Done MainWindow::ask_new_target(const std::string& directory) {
    const auto pending = tools_.project();
    if (!pending) {
        return std::unexpected{pending.error()};
    }
    const auto index = model::directory_index(pending->project, directory);
    if (!index) {
        return {};
    }
    NewTargetDialog dialog(*pending, *index, this);
    if (dialog.exec() != QDialog::Accepted) {
        return {};
    }
    return tools_.create_target(dialog.request());
}

// The dialog pushes only a new option; the condition is set here, on OK.
tool::ProjectTools::Done MainWindow::ask_directory_condition(const std::string& directory) {
    ValueConditionDialog dialog(tools_, DirectorySubject{.source_path = directory}, this);
    if (dialog.exec() != QDialog::Accepted) {
        return {};
    }
    return tools_.set_directory_condition(directory, dialog.directory_condition());
}

}  // namespace agentic_cmake::gui
