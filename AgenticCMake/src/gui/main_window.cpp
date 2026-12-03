#include "gui/main_window.h"

#include <memory>
#include <ranges>
#include <utility>

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCoreApplication>
#include <QMessageBox>
#include <QMetaObject>
#include <QSettings>
#include <QStatusBar>

#include "cmake/call_extent.h"
#include "gui/cmake_file_view.h"
#include "gui/dependency_graph_panel.h"
#include "gui/open_project_dialog.h"
#include "gui/project_tree_panel.h"
#include "gui/theme.h"
#include "gui/variables_panel.h"
#include "settings/theme_setting.h"

namespace agentic_cmake::gui {

namespace {

QString window_tr(const char* text) { return QCoreApplication::translate("MainWindow", text); }

}  // namespace

QString window_title(const std::filesystem::path& source) {
    return window_tr("%1 - Agentic CMake").arg(QString::fromStdString(source.filename().string()));
}

QString load_error_text(const std::filesystem::path& source, const std::string& error) {
    return window_tr("Cannot open the project in %1:\n\n%2")
        .arg(QString::fromStdString(source.string()), QString::fromStdString(error));
}

FileLocation directory_location(const std::filesystem::path& source, const std::string& directory) {
    return {.file = source / directory / "CMakeLists.txt", .first_line = 1, .last_line = 1};
}

std::optional<FileLocation> definition_location(const model::Project& project, const std::filesystem::path& source,
                                                const std::string& name, const FileReader& read) {
    const auto target = project.find_target(name);
    if (!target) {
        return std::nullopt;
    }
    FileLocation location{.file = source / target->definition_file};
    if (const auto last_line = cmake::call_last_line(read(location.file), target->definition_line)) {
        location.first_line = target->definition_line;
        location.last_line = *last_line;
    }
    return location;
}

ThemeMenu theme_menu(std::string_view current_id) {
    ThemeMenu menu;
    for (const auto& palette : built_in_palettes()) {
        menu.entries.push_back({.id = std::string(palette.id), .name = display_name(palette),
                                .checked = palette.id == current_id});
    }
    return menu;
}

Palette choose_palette(QSettings& settings, std::string_view id) {
    const auto palette = palette_by_id(id);
    settings::write_theme_id(settings, palette.id);
    return palette;
}

Palette startup_palette(const QSettings& settings) { return palette_by_id(settings::read_theme_id(settings)); }

void apply_to_application(const Palette& palette) {
    QApplication::setStyle(application_style());
    QApplication::setPalette(to_qpalette(palette));
    static_cast<QApplication*>(QCoreApplication::instance())->setStyleSheet(to_stylesheet(palette));
}

ReconfigureRequest reconfigure_request(const std::filesystem::path& source, const std::filesystem::path& build,
                                       std::vector<cmake::CacheEntry> changes) {
    return {.source = source, .build = build, .changes = std::move(changes)};
}

bool keeps_pending_changes(const LoadResult& result) { return !result.has_value(); }

MainWindow::MainWindow(ProjectLoader loader, QWidget* parent)
    : QMainWindow(parent),
      loader_(std::move(loader)),
      file_view_(new CMakeFileView),
      tree_panel_(new ProjectTreePanel),
      graph_panel_(new DependencyGraphPanel),
      variables_panel_(new VariablesPanel) {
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
    variables_panel_->on_configure([this](std::vector<cmake::CacheEntry> changes) { reconfigure(std::move(changes)); });
}

void MainWindow::open_project(const std::filesystem::path& source, const std::optional<std::filesystem::path>& build) {
    load(source, build, {});
}

void MainWindow::load(const std::filesystem::path& source, const std::optional<std::filesystem::path>& build,
                      std::vector<cmake::CacheEntry> changes) {
    if (worker_.joinable()) {
        worker_.join();
    }
    ui_.action_open->setEnabled(false);
    statusBar()->showMessage(window_tr("Configuring…"));
    worker_ = std::jthread([this, source, build, changes = std::move(changes)] {
        auto result = std::make_shared<LoadResult>(loader_(source, build, changes));
        QMetaObject::invokeMethod(
            this, [this, source, result] { finish_loading(source, *result); }, Qt::QueuedConnection);
    });
}

void MainWindow::apply_palette(const Palette& palette) {
    apply_to_application(palette);
    graph_panel_->set_palette(palette);
    graph_panel_->show_project(project_);
    const auto menu = theme_menu(palette.id);
    for (const auto& [action, entry] : std::views::zip(theme_actions(), menu.entries)) {
        action->setChecked(entry.checked);
    }
}

ProjectTreePanel& MainWindow::tree_panel() const { return *tree_panel_; }
DependencyGraphPanel& MainWindow::graph_panel() const { return *graph_panel_; }
VariablesPanel& MainWindow::variables_panel() const { return *variables_panel_; }
CMakeFileView& MainWindow::file_view() const { return *file_view_; }

ProjectLoader MainWindow::default_loader() {
    return [](const std::filesystem::path& source, const std::optional<std::filesystem::path>& build,
              const std::vector<cmake::CacheEntry>& changes) { return loader::load_project(source, build, changes); };
}

std::array<QAction*, 3> MainWindow::theme_actions() const {
    return {ui_.action_theme_dark, ui_.action_theme_light, ui_.action_theme_high_contrast};
}

void MainWindow::connect_theme_menu() {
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

void MainWindow::ask_project() {
    OpenProjectDialog dialog(this);
    if (dialog.exec() == QDialog::Accepted) {
        open_project(dialog.cmake_lists_path().parent_path(), dialog.build_folder());
    }
}

void MainWindow::reconfigure(std::vector<cmake::CacheEntry> changes) {
    auto request = reconfigure_request(source_, build_folder_, std::move(changes));
    load(request.source, request.build, std::move(request.changes));
}

void MainWindow::finish_loading(const std::filesystem::path& source, const LoadResult& result) {
    statusBar()->clearMessage();
    ui_.action_open->setEnabled(true);
    if (keeps_pending_changes(result)) {
        show_error(source, result.error());
        return;
    }
    source_ = source;
    build_folder_ = result->build_folder;
    project_ = result->project;
    tree_panel_->show_project(project_, source_);
    graph_panel_->show_project(project_);
    graph_panel_->fit_graph();
    variables_panel_->show_entries(result->cache);
    file_view_->load_file(source_ / "CMakeLists.txt");
    setWindowTitle(window_title(source_));
}

void MainWindow::show_error(const std::filesystem::path& source, const std::string& error) {
    auto* box = new QMessageBox(QMessageBox::Critical, window_tr("Cannot open project"),
                                load_error_text(source, error), QMessageBox::Ok, this);
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->open();
}

void MainWindow::show_directory(const std::string& path) {
    file_view_->load_file(directory_location(source_, path).file);
}

void MainWindow::show_definition(const std::string& name) {
    const auto read = [](const std::filesystem::path& file) { return read_cmake_file(file).text.toStdString(); };
    if (const auto location = definition_location(project_, source_, name, read)) {
        file_view_->load_file(location->file);
        file_view_->show_lines(location->first_line, location->last_line);
    }
}

}  // namespace agentic_cmake::gui
