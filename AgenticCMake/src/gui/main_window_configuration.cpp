// The part of MainWindow that drives the panel "Configuration and output" (Configure, Clean configuration, the
// problems and the Log of each load) and the panel entries of the View menu.
#include "gui/main_window.h"

#include <utility>
#include <variant>

#include <QAction>
#include <QDockWidget>
#include <QMenu>
#include <QStatusBar>

#include "cmake/clean_build_folder.h"
#include "gui/cmake_file_view.h"
#include "gui/configuration_panel.h"
#include "gui/presets_controller.h"

namespace agentic_cmake::gui {

void MainWindow::connect_configuration() {
    configuration_panel_->on_configure([this] { configure_project(); });
    configuration_panel_->on_clean([this] { ask_clean(); });
    configuration_panel_->on_show_location([this](const FileLocation& location) {
        show_file(location.file);
        file_view_->show_lines(location.first_line, location.last_line);
    });
    set_loading(false);
}

std::array<QDockWidget*, PanelCount> MainWindow::docks() const {
    return {ui_.tree_dock,    ui_.graph_dock,          ui_.variables_dock,     ui_.target_dock,
            ui_.presets_dock, ui_.preset_details_dock, ui_.configuration_dock, ui_.prompt_dock};
}

// Each panel entry is the toggle action of its dock: checked while the dock is shown, it closes or shows it.
void MainWindow::connect_view_menu() {
    const auto all = docks();
    std::array<bool, PanelCount> shown{};
    for (std::size_t panel = 0; panel < PanelCount; ++panel) {
        shown[panel] = all[panel]->isVisibleTo(this);
    }
    auto* before = ui_.menu_theme->menuAction();
    for (const auto& item : view_menu(shown)) {
        if (item.kind == ViewItemKind::Panel) {
            auto* dock = all[static_cast<std::size_t>(item.panel)];
            dock->setWindowTitle(item.title);
            ui_.menu_view->insertAction(before, dock->toggleViewAction());
        } else if (item.kind == ViewItemKind::Separator) {
            ui_.menu_view->insertSeparator(before);
        }
    }
}

void MainWindow::configure_project() {
    const auto again = configure_again(presets_->active(), source_, build_folder_);
    if (const auto* preset = std::get_if<ConfigureWithPreset>(&again)) {
        reconfigure_with_preset(preset->name);
    } else {
        reconfigure({});
    }
}

void MainWindow::ask_clean() {
    const auto confirmation = clean_confirmation(build_folder_);
    QMessageBox box(QMessageBox::Question, confirmation.title, confirmation.text, confirmation.buttons, this);
    box.setDefaultButton(confirmation.default_button);
    if (box.exec() != QMessageBox::Yes) {
        return;
    }
    if (auto problem = clean_configuration(build_folder_, source_, cmake::clean_build_folder,
                                           [this] { configure_project(); })) {
        show_problems({std::move(*problem)}, true);
    }
}

void MainWindow::show_outcome(const LoadRequest& request, const LoadResult& result, const LoadOutcome& outcome) {
    if (request.configure) {
        configuration_panel_->set_source_folder(request.location);
        configuration_panel_->show_configure(*request.configure, result ? result->output : result.error().output);
    }
    show_problems(outcome.problems, outcome.raise_problems);
    if (!outcome.status.isEmpty()) {
        statusBar()->showMessage(outcome.status);
    }
}

void MainWindow::show_problems(std::vector<cmake::CMakeMessage> problems, bool raise) {
    configuration_panel_->set_problems(std::move(problems));
    if (raise) {
        configuration_panel_->show_problems_tab();
        ui_.configuration_dock->show();
        ui_.configuration_dock->raise();
    }
}

}  // namespace agentic_cmake::gui
