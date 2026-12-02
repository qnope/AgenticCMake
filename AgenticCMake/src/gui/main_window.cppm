module;

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCoreApplication>
#include <QDialog>
#include <QMainWindow>
#include <QMessageBox>
#include <QSettings>
#include <QStatusBar>

#include "ui_main_window.h"

export module agentic_cmake.gui.main_window;

import std;

import agentic_cmake.model.project;
import agentic_cmake.model.project_loader;
import agentic_cmake.gui.project_tree_panel;
import agentic_cmake.gui.dependency_graph_panel;
import agentic_cmake.gui.variables_panel;
import agentic_cmake.gui.cmake_file_view;
import agentic_cmake.gui.open_project_dialog;
import agentic_cmake.gui.palette;
import agentic_cmake.gui.theme;
import agentic_cmake.settings.theme_setting;

namespace agentic_cmake::gui {

QString window_tr(const char* text) { return QCoreApplication::translate("MainWindow", text); }

}  // namespace agentic_cmake::gui

export namespace agentic_cmake::gui {

// A line of a file to show in the CMakeLists view.
struct FileLocation {
    std::filesystem::path file;
    int line = 1;
    friend bool operator==(const FileLocation&, const FileLocation&) = default;
};

QString window_title(const std::filesystem::path& source) {
    return window_tr("%1 - Agentic CMake").arg(QString::fromStdString(source.filename().string()));
}

QString load_error_text(const std::filesystem::path& source, const std::string& error) {
    return window_tr("Cannot open the project in %1:\n\n%2")
        .arg(QString::fromStdString(source.string()), QString::fromStdString(error));
}

// The CMakeLists.txt of a directory of the project, from its top.
FileLocation directory_location(const std::filesystem::path& source, const std::string& directory) {
    return {.file = source / directory / "CMakeLists.txt", .line = 1};
}

// Where the target is defined, or nothing for an unknown target.
std::optional<FileLocation> definition_location(const model::Project& project, const std::filesystem::path& source,
                                                const std::string& name) {
    const auto target = project.find_target(name);
    if (!target) {
        return std::nullopt;
    }
    return FileLocation{.file = source / target->definition_file, .line = target->definition_line};
}

// An entry of the View > Theme menu.
struct ThemeEntry {
    std::string id;
    QString name;
    bool checked = false;
};

// The View > Theme menu: one exclusive entry per built-in palette.
struct ThemeMenu {
    bool exclusive = true;
    std::vector<ThemeEntry> entries;
};

ThemeMenu theme_menu(std::string_view current_id) {
    ThemeMenu menu;
    for (const auto& palette : built_in_palettes()) {
        menu.entries.push_back({.id = std::string(palette.id), .name = display_name(palette),
                                .checked = palette.id == current_id});
    }
    return menu;
}

// The palette the user picked, saved in the settings.
Palette choose_palette(QSettings& settings, std::string_view id) {
    const auto palette = palette_by_id(id);
    settings::write_theme_id(settings, palette.id);
    return palette;
}

// The palette to apply when the application starts.
Palette startup_palette(const QSettings& settings) { return palette_by_id(settings::read_theme_id(settings)); }

// Applies the palette to the whole application; Fusion, so that every style follows the palette.
void apply_to_application(const Palette& palette) {
    QApplication::setStyle(application_style());
    QApplication::setPalette(to_qpalette(palette));
    qApp->setStyleSheet(to_stylesheet(palette));
}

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
        connect_theme_menu();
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

    // Applies the palette to the application and the graph, and checks its menu entry.
    void apply_palette(const Palette& palette) {
        apply_to_application(palette);
        graph_panel_->set_palette(palette);
        graph_panel_->show_project(project_);
        const auto menu = theme_menu(palette.id);
        for (const auto& [action, entry] : std::views::zip(theme_actions(), menu.entries)) {
            action->setChecked(entry.checked);
        }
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

    // The actions of View > Theme, in the order of built_in_palettes().
    [[nodiscard]] std::array<QAction*, 3> theme_actions() const {
        return {ui_.action_theme_dark, ui_.action_theme_light, ui_.action_theme_high_contrast};
    }

    void connect_theme_menu() {
        const auto menu = theme_menu("");
        auto* group = new QActionGroup(this);
        group->setExclusive(menu.exclusive);
        for (const auto& [action, entry] : std::views::zip(theme_actions(), menu.entries)) {
            group->addAction(action);
            connect(action, &QAction::triggered, this, [this, id = entry.id] {
                QSettings settings;
                apply_palette(choose_palette(settings, id));
            });
        }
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
        setWindowTitle(window_title(source_));
    }

    void show_error(const std::filesystem::path& source, const std::string& error) {
        auto* box = new QMessageBox(QMessageBox::Critical, window_tr("Cannot open project"),
                                    load_error_text(source, error),
                                    QMessageBox::Ok, this);
        box->setAttribute(Qt::WA_DeleteOnClose);
        box->open();
    }

    void show_directory(const std::string& path) {
        file_view_->load_file(directory_location(source_, path).file);
    }

    void show_definition(const std::string& name) {
        if (const auto location = definition_location(project_, source_, name)) {
            file_view_->load_file(location->file);
            file_view_->show_line(location->line);
        }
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
