#include "gui/main_window.h"

#include <memory>
#include <ranges>
#include <utility>

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCoreApplication>
#include <QItemSelectionModel>
#include <QMessageBox>
#include <QMetaObject>
#include <QSettings>
#include <QStatusBar>

#include "loader/cmake_project_source.h"
#include "gui/cmake_file_view.h"
#include "gui/dependency_graph_panel.h"
#include "gui/new_project_dialog.h"
#include "gui/open_project_dialog.h"
#include "gui/open_read_only_dialog.h"
#include "gui/project_tree_panel.h"
#include "gui/target_details_panel.h"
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

std::expected<ProjectFolders, std::string> create_new_project(std::string_view name,
                                                              const std::filesystem::path& parent,
                                                              const NewProjectWriter& write) {
    if (auto written = write(name, parent); !written) {
        return std::unexpected(std::move(written.error()));
    }
    return ProjectFolders{.source = parent / name, .build = std::nullopt};
}

QString new_project_error_text(const std::filesystem::path& folder, const std::string& error) {
    return window_tr("Cannot create the project in %1:\n\n%2")
        .arg(QString::fromStdString(folder.string()), QString::fromStdString(error));
}

MainWindow::MainWindow(CMakeSourceFactory cmake_sources, QWidget* parent)
    : QMainWindow(parent),
      cmake_sources_(std::move(cmake_sources)),
      file_view_(new CMakeFileView),
      tree_panel_(new ProjectTreePanel),
      graph_panel_(new DependencyGraphPanel),
      variables_panel_(new VariablesPanel),
      target_panel_(new TargetDetailsPanel) {
    ui_.setupUi(this);
    ui_.central_layout->addWidget(file_view_);
    ui_.tree_dock->setWidget(tree_panel_);
    ui_.graph_dock->setWidget(graph_panel_);
    ui_.variables_dock->setWidget(variables_panel_);
    ui_.target_dock->setWidget(target_panel_);
    splitDockWidget(ui_.graph_dock, ui_.variables_dock, Qt::Vertical);
    // Target and Variables share the lower right area; Target, which follows the selection, is raised.
    tabifyDockWidget(ui_.variables_dock, ui_.target_dock);
    ui_.target_dock->raise();
    resizeDocks({ui_.tree_dock, ui_.graph_dock}, {TreeDockWidth, RightDocksWidth}, Qt::Horizontal);
    resizeDocks({ui_.graph_dock, ui_.variables_dock}, {GraphDockHeight, VariablesDockHeight}, Qt::Vertical);
    connect(ui_.action_new_project, &QAction::triggered, this, [this] { ask_new_project(); });
    connect(ui_.action_open, &QAction::triggered, this, [this] { ask_project(); });
    connect(ui_.action_open_read_only, &QAction::triggered, this, [this] { ask_read_only_project(); });
    connect(ui_.action_quit, &QAction::triggered, this, &QMainWindow::close);
    connect_theme_menu();
    connect_panels();
}

void MainWindow::open_project(const std::filesystem::path& source, const std::optional<std::filesystem::path>& build) {
    load(cmake_sources_(source, build, {}), source, window_tr("Configuring…"));
}

void MainWindow::open_read_only(const QString& location) {
    load(read_only_source(make_reader(reader_choice(location))), location.toStdString(), window_tr("Reading…"));
}

void MainWindow::load(std::shared_ptr<const loader::ProjectSource> source, const std::filesystem::path& location,
                      const QString& message) {
    if (worker_.joinable()) {
        worker_.join();
    }
    set_loading(true);
    statusBar()->showMessage(message);
    worker_ = std::jthread([this, source = std::move(source), location] {
        auto result = std::make_shared<LoadResult>(source->load());
        QMetaObject::invokeMethod(
            this, [this, location, result] { finish_loading(location, *result); }, Qt::QueuedConnection);
    });
}

void MainWindow::apply_palette(const Palette& palette) {
    apply_to_application(palette);
    graph_panel_->set_palette(palette);
    graph_panel_->show_project(project_);
    file_view_->set_palette(palette);
    const auto menu = theme_menu(palette.id);
    for (const auto& [action, entry] : std::views::zip(theme_actions(), menu.entries)) {
        action->setChecked(entry.checked);
    }
}

ProjectTreePanel& MainWindow::tree_panel() const { return *tree_panel_; }
DependencyGraphPanel& MainWindow::graph_panel() const { return *graph_panel_; }
VariablesPanel& MainWindow::variables_panel() const { return *variables_panel_; }
CMakeFileView& MainWindow::file_view() const { return *file_view_; }
TargetDetailsPanel& MainWindow::target_panel() const { return *target_panel_; }

CMakeSourceFactory MainWindow::default_cmake_sources() {
    return [](const std::filesystem::path& source, const std::optional<std::filesystem::path>& build,
              std::vector<cmake::CacheEntry> changes) -> std::unique_ptr<loader::ProjectSource> {
        return std::make_unique<loader::CMakeProjectSource>(source, build, std::move(changes));
    };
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

void MainWindow::connect_panels() {
    auto& selection = tree_panel_->selection_model();
    graph_panel_->set_selection_model(selection);
    target_panel_->set_selection_model(selection);
    connect(&selection, &QItemSelectionModel::currentChanged, this, [this](const QModelIndex& current) {
        if (!current.isValid()) {
            return;
        }
        if (const auto name = target_name(current); !name.empty()) {
            show_definition(name);
        } else {
            show_directory(current.data(model::ProjectTreeModel::ValueRole).toString().toStdString());
        }
    });
    variables_panel_->on_configure([this](std::vector<cmake::CacheEntry> changes) { reconfigure(std::move(changes)); });
}

void MainWindow::ask_project() {
    OpenProjectDialog dialog(this);
    if (dialog.exec() == QDialog::Accepted) {
        open_project(dialog.cmake_lists_path().parent_path(), dialog.build_folder());
    }
}

void MainWindow::ask_new_project() {
    NewProjectDialog dialog(this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    const auto folders = create_new_project(dialog.name(), dialog.parent_folder());
    if (!folders) {
        show_message(QMessageBox::Critical, window_tr("Cannot create project"),
                     new_project_error_text(dialog.parent_folder() / dialog.name(), folders.error()));
        return;
    }
    open_project(folders->source, folders->build);
}

void MainWindow::ask_read_only_project() {
    OpenReadOnlyDialog dialog(this);
    if (dialog.exec() == QDialog::Accepted) {
        open_read_only(dialog.location());
    }
}

void MainWindow::reconfigure(std::vector<cmake::CacheEntry> changes) {
    auto request = reconfigure_request(source_, build_folder_, std::move(changes));
    load(cmake_sources_(request.source, request.build, std::move(request.changes)), request.source,
         window_tr("Configuring…"));
}

void MainWindow::set_loading(bool loading) {
    ui_.action_new_project->setEnabled(!loading);
    ui_.action_open->setEnabled(!loading);
    ui_.action_open_read_only->setEnabled(!loading);
}

void MainWindow::finish_loading(const std::filesystem::path& location, const LoadResult& result) {
    statusBar()->clearMessage();
    set_loading(false);
    if (keeps_pending_changes(result)) {
        show_error(location, result.error());
        return;
    }
    read_only_ = result->read_only;
    source_ = read_only_ ? std::filesystem::path{} : location;
    build_folder_ = result->build_folder.value_or(std::filesystem::path{});
    project_ = result->project;
    texts_ = result->texts;
    // The tree names its root row after the folder; a read-only project has no local folder, only a name.
    const auto location_text = QString::fromStdString(location.string());
    tree_panel_->show_project(project_, read_only_ ? std::filesystem::path{read_only_project_name(location_text)}
                                                   : source_);
    // Nothing is selected in the new project.
    target_panel_->show_project(project_);
    graph_panel_->show_project(project_);
    graph_panel_->fit_graph();
    variables_panel_->show_entries(result->variables);
    variables_panel_->set_read_only(read_only_);
    show_file(read_only_ ? std::filesystem::path{"CMakeLists.txt"} : source_ / "CMakeLists.txt");
    setWindowTitle(read_only_ ? read_only_title(location_text) : window_title(source_));
    show_missing_files(result->missing_files);
}

void MainWindow::show_error(const std::filesystem::path& source, const std::string& error) {
    show_message(QMessageBox::Critical, window_tr("Cannot open project"), load_error_text(source, error));
}

void MainWindow::show_message(QMessageBox::Icon icon, const QString& title, const QString& text) {
    auto* box = new QMessageBox(icon, title, text, QMessageBox::Ok, this);
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->open();
}

void MainWindow::show_missing_files(const std::vector<loader::MissingFile>& missing_files) {
    const auto text = missing_files_text(missing_files);
    if (text.isEmpty()) {
        return;
    }
    show_message(QMessageBox::Warning, window_tr("Missing files"), text);
}

// A read-only project shows the texts read without cmake, a configured one its files on disk.
void MainWindow::show_file(const std::filesystem::path& file) {
    if (read_only_) {
        file_view_->load_text(QString::fromStdString(file.generic_string()),
                              QString::fromStdString(read_only_text(texts_, file)));
    } else {
        file_view_->load_file(file);
    }
}

void MainWindow::show_directory(const std::string& path) {
    show_file(read_only_ ? read_only_directory_location(path).file : directory_location(source_, path).file);
}

void MainWindow::show_definition(const std::string& name) {
    const auto read = [](const std::filesystem::path& file) { return read_cmake_file(file).text.toStdString(); };
    const auto location = read_only_ ? read_only_definition_location(project_, texts_, name)
                                     : definition_location(project_, source_, name, read);
    if (location) {
        show_file(location->file);
        file_view_->show_lines(location->first_line, location->last_line);
    }
}

}  // namespace agentic_cmake::gui
