module;

#include <QAction>
#include <QCoreApplication>
#include <QDialog>
#include <QMainWindow>
#include <QMessageBox>
#include <QStatusBar>

#include "ui_main_window.h"

#include <expected>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <utility>

export module agentic_cmake.gui.main_window;

import agentic_cmake.model.project;
import agentic_cmake.model.project_loader;
import agentic_cmake.gui.project_tree_panel;
import agentic_cmake.gui.dependency_graph_panel;
import agentic_cmake.gui.variables_panel;
import agentic_cmake.gui.cmake_file_view;
import agentic_cmake.gui.open_project_dialog;

namespace agentic_cmake::gui {

QString window_tr(const char* text) { return QCoreApplication::translate("MainWindow", text); }

}  // namespace agentic_cmake::gui

export namespace agentic_cmake::gui {

// Loads a project from its source folder and an optional build folder.
using LoadResult = std::expected<model::LoadedProject, std::string>;
using ProjectLoader = std::function<LoadResult(
    const std::filesystem::path&, const std::optional<std::filesystem::path>&)>;

// The main window: the CMakeLists view in the centre, the panels in docks, the selection linked between them.
class MainWindow : public QMainWindow {
public:
    explicit MainWindow(ProjectLoader loader = default_loader(), QWidget* parent = nullptr)
        : QMainWindow(parent), loader_(std::move(loader)) {
        ui_.setupUi(this);
        ui_.central_layout->addWidget(file_view_);
        ui_.tree_dock->setWidget(tree_panel_);
        ui_.graph_dock->setWidget(graph_panel_);
        ui_.variables_dock->setWidget(variables_panel_);
        splitDockWidget(ui_.graph_dock, ui_.variables_dock, Qt::Vertical);
        resizeDocks({ui_.tree_dock, ui_.graph_dock}, {TreeDockWidth, RightDocksWidth}, Qt::Horizontal);
        resizeDocks({ui_.graph_dock, ui_.variables_dock}, {GraphDockHeight, VariablesDockHeight}, Qt::Vertical);
        connect(ui_.action_open, &QAction::triggered, this, [this] { ask_project(); });
        connect(ui_.action_quit, &QAction::triggered, this, &QMainWindow::close);
        tree_panel_->on_directory_selected([this](const std::string& path) { show_directory(path); });
        tree_panel_->on_target_selected([this](const std::string& name) {
            graph_panel_->select_target(name);
            show_definition(name);
        });
        graph_panel_->on_target_clicked([this](const std::string& name) {
            tree_panel_->select_target(name);
            show_definition(name);
        });
    }

    // Loads the project in the background; the panels change only when it succeeds.
    void open_project(const std::filesystem::path& source, const std::optional<std::filesystem::path>& build) {
        if (worker_.joinable()) {
            worker_.join();
        }
        ui_.action_open->setEnabled(false);
        statusBar()->showMessage(window_tr("Configuring…"));
        worker_ = std::jthread([this, source, build] {
            auto result = std::make_shared<LoadResult>(loader_(source, build));
            QMetaObject::invokeMethod(
                this, [this, source, result] { finish_loading(source, *result); }, Qt::QueuedConnection);
        });
    }

    [[nodiscard]] ProjectTreePanel& tree_panel() const { return *tree_panel_; }
    [[nodiscard]] DependencyGraphPanel& graph_panel() const { return *graph_panel_; }
    [[nodiscard]] VariablesPanel& variables_panel() const { return *variables_panel_; }
    [[nodiscard]] CMakeFileView& file_view() const { return *file_view_; }

private:
    static constexpr int TreeDockWidth = 260;
    static constexpr int RightDocksWidth = 460;
    static constexpr int GraphDockHeight = 440;
    static constexpr int VariablesDockHeight = 300;

    static ProjectLoader default_loader() {
        return [](const std::filesystem::path& source, const std::optional<std::filesystem::path>& build) {
            return model::load_project(source, build);
        };
    }

    void ask_project() {
        OpenProjectDialog dialog(this);
        if (dialog.exec() == QDialog::Accepted) {
            open_project(dialog.cmake_lists_path().parent_path(), dialog.build_folder());
        }
    }

    void finish_loading(const std::filesystem::path& source, const LoadResult& result) {
        statusBar()->clearMessage();
        ui_.action_open->setEnabled(true);
        if (!result) {
            show_error(source, result.error());
            return;
        }
        source_ = source;
        project_ = result->project;
        tree_panel_->show_project(project_, source_);
        graph_panel_->show_project(project_);
        graph_panel_->fit_graph();
        variables_panel_->show_entries(result->cache);
        file_view_->load_file(source_ / "CMakeLists.txt");
        setWindowTitle(window_tr("%1 - Agentic CMake").arg(QString::fromStdString(source_.filename().string())));
    }

    void show_error(const std::filesystem::path& source, const std::string& error) {
        auto* box = new QMessageBox(QMessageBox::Critical, window_tr("Cannot open project"),
                                    window_tr("Cannot open the project in %1:\n\n%2")
                                        .arg(QString::fromStdString(source.string()), QString::fromStdString(error)),
                                    QMessageBox::Ok, this);
        box->setAttribute(Qt::WA_DeleteOnClose);
        box->open();
    }

    void show_directory(const std::string& path) {
        file_view_->load_file(source_ / path / "CMakeLists.txt");
    }

    void show_definition(const std::string& name) {
        const auto target = project_.find_target(name);
        if (!target) {
            return;
        }
        file_view_->load_file(source_ / target->definition_file);
        file_view_->show_line(target->definition_line);
    }

    Ui::MainWindow ui_;
    ProjectLoader loader_;
    CMakeFileView* file_view_ = new CMakeFileView;
    ProjectTreePanel* tree_panel_ = new ProjectTreePanel;
    DependencyGraphPanel* graph_panel_ = new DependencyGraphPanel;
    VariablesPanel* variables_panel_ = new VariablesPanel;
    std::filesystem::path source_;
    model::Project project_;
    std::jthread worker_;
};

}  // namespace agentic_cmake::gui
