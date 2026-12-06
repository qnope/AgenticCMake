#include "gui/main_window.h"

#include <memory>
#include <utility>

#include <QAction>
#include <QApplication>
#include <QCoreApplication>
#include <QItemSelectionModel>
#include <QMessageBox>
#include <QMetaObject>
#include <QStatusBar>

#include "gui/cmake_file_view.h"
#include "gui/dependency_graph_panel.h"
#include "gui/open_project_dialog.h"
#include "gui/open_read_only_dialog.h"
#include "gui/configuration_panel.h"
#include "gui/preset_details_panel.h"
#include "gui/presets_controller.h"
#include "gui/presets_panel.h"
#include "gui/presets_use.h"
#include "gui/project_tree_panel.h"
#include "gui/target_details_panel.h"
#include "gui/theme.h"
#include "gui/variables_panel.h"
#include "loader/cmake_project_source.h"

namespace agentic_cmake::gui {

namespace {

QString window_tr(const char* text) { return QCoreApplication::translate("MainWindow", text); }

}  // namespace

QString window_title(const std::filesystem::path& source) {
    return window_tr("%1 - Agentic CMake").arg(QString::fromStdString(source.filename().string()));
}

QString load_error_title(tool::LoadKind kind) {
    return kind == tool::LoadKind::Reconfigure ? window_tr("Cannot reconfigure the project")
                                                : window_tr("Cannot open project");
}

QString load_error_text(const std::filesystem::path& source, tool::LoadKind kind, const std::string& error) {
    const auto text = kind == tool::LoadKind::Reconfigure ? window_tr("Cannot reconfigure the project in %1:\n\n%2")
                                                           : window_tr("Cannot open the project in %1:\n\n%2");
    return text.arg(QString::fromStdString(source.string()), QString::fromStdString(error));
}

ReconfigureRequest reconfigure_request(const std::filesystem::path& source, const std::filesystem::path& build,
                                       std::vector<cmake::CacheEntry> changes) {
    return {.source = source, .build = build, .changes = std::move(changes)};
}

MainWindow::MainWindow(CMakeSourceFactory cmake_sources, QWidget* parent)
    : QMainWindow(parent),
      cmake_sources_(std::move(cmake_sources)),
      file_view_(new CMakeFileView),
      tree_panel_(new ProjectTreePanel),
      graph_panel_(new DependencyGraphPanel),
      variables_panel_(new VariablesPanel),
      target_panel_(new TargetDetailsPanel),
      presets_panel_(new PresetsPanel),
      preset_details_panel_(new PresetDetailsPanel),
      configuration_panel_(new ConfigurationPanel) {
    ui_.setupUi(this);
    place_panels();
    connect(ui_.action_new_project, &QAction::triggered, this, [this] { ask_new_project(); });
    connect(ui_.action_open, &QAction::triggered, this, [this] { ask_project(); });
    connect(ui_.action_open_read_only, &QAction::triggered, this, [this] { ask_read_only_project(); });
    connect(ui_.action_quit, &QAction::triggered, this, &QMainWindow::close);
    connect_theme_menu();
    connect_panels();
    connect_editing();
    connect_presets();
    connect_configuration();
    connect_view_menu();
}

// The prompt panel goes before the members: its session is one of them.
MainWindow::~MainWindow() { delete ui_.prompt_dock->widget(); }

void MainWindow::place_panels() {
    ui_.central_layout->addWidget(file_view_);
    ui_.tree_dock->setWidget(tree_panel_);
    ui_.graph_dock->setWidget(graph_panel_);
    ui_.variables_dock->setWidget(variables_panel_);
    ui_.target_dock->setWidget(target_panel_);
    ui_.presets_dock->setWidget(presets_panel_);
    ui_.preset_details_dock->setWidget(preset_details_panel_);
    ui_.configuration_dock->setWidget(configuration_panel_);
    splitDockWidget(ui_.graph_dock, ui_.variables_dock, Qt::Vertical);
    // Target and Variables share the lower right area; Target, which follows the selection, is raised.
    tabifyDockWidget(ui_.variables_dock, ui_.target_dock);
    ui_.target_dock->raise();
    // Presets and their details share the left area with the project tree, below it.
    splitDockWidget(ui_.tree_dock, ui_.presets_dock, Qt::Vertical);
    // The details of the selected preset show below the list, both visible at once.
    splitDockWidget(ui_.presets_dock, ui_.preset_details_dock, Qt::Vertical);
    place_prompt_panel();
    resizeDocks({ui_.tree_dock, ui_.graph_dock}, {TreeDockWidth, RightDocksWidth}, Qt::Horizontal);
    resizeDocks({ui_.graph_dock, ui_.variables_dock}, {GraphDockHeight, VariablesDockHeight}, Qt::Vertical);
}

void MainWindow::open_project(const std::filesystem::path& source, const std::optional<std::filesystem::path>& build) {
    load({.source = cmake_sources_(source, build, {}), .presets_reader = loader::local_file_reader(source),
          .location = source, .message = window_tr("Configuring…"), .kind = tool::LoadKind::Open,
          .configure = logged_configure(source, build, {}, std::nullopt)});
}

void MainWindow::open_read_only(const QString& location) {
    const auto reader = make_reader(reader_choice(location));
    load({.source = read_only_source(reader), .presets_reader = reader, .location = location.toStdString(),
          .message = window_tr("Reading…"), .kind = tool::LoadKind::Open});
}

// The project and its presets are read in the worker: an HTTP reader runs its own event loop in its thread.
void MainWindow::load(LoadRequest request) {
    if (worker_.joinable()) {
        worker_.join();
    }
    set_loading(true);
    statusBar()->showMessage(request.message);
    start_load(prompt_session_, [&] {
        worker_ = std::jthread([this, request = std::move(request)] {
            auto result = std::make_shared<LoadResult>(request.source->load());
            auto presets = std::make_shared<loader::LoadedPresets>(
                result->has_value() ? loader::load_presets(request.presets_reader) : loader::LoadedPresets{});
            QMetaObject::invokeMethod(
                this, [this, request, result, presets] { finish_loading(request, *result, std::move(*presets)); },
                Qt::QueuedConnection);
        });
    });
}

ProjectTreePanel& MainWindow::tree_panel() const { return *tree_panel_; }
DependencyGraphPanel& MainWindow::graph_panel() const { return *graph_panel_; }
VariablesPanel& MainWindow::variables_panel() const { return *variables_panel_; }
CMakeFileView& MainWindow::file_view() const { return *file_view_; }
TargetDetailsPanel& MainWindow::target_panel() const { return *target_panel_; }
PresetsPanel& MainWindow::presets_panel() const { return *presets_panel_; }

CMakeSourceFactory MainWindow::default_cmake_sources() {
    return [](const std::filesystem::path& source, const std::optional<std::filesystem::path>& build,
              std::vector<cmake::CacheEntry> changes) -> std::unique_ptr<loader::ProjectSource> {
        return std::make_unique<loader::CMakeProjectSource>(source, build, std::move(changes));
    };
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
}

void MainWindow::connect_presets() {
    presets_ = std::make_unique<PresetsController>(
        *presets_panel_, *preset_details_panel_, *configuration_panel_, tools_,
        PresetsController::Hooks{
            .configure_with = [this](const std::string& preset) { reconfigure_with_preset(preset); },
            .show_error = [this](const QString& title,
                                 const QString& text) { show_message(QMessageBox::Critical, title, text); },
            .details_shown = [this] { ui_.preset_details_dock->raise(); }});
}

void MainWindow::ask_project() {
    OpenProjectDialog dialog(this);
    if (dialog.exec() == QDialog::Accepted) {
        open_project(dialog.cmake_lists_path().parent_path(), dialog.build_folder());
    }
}

void MainWindow::ask_read_only_project() {
    OpenReadOnlyDialog dialog(this);
    if (dialog.exec() == QDialog::Accepted) {
        open_read_only(dialog.location());
    }
}

void MainWindow::reconfigure(std::vector<cmake::CacheEntry> changes) {
    auto request = reconfigure_request(source_, build_folder_, std::move(changes));
    auto logged = logged_configure(request.source, request.build, request.changes, std::nullopt);
    load({.source = cmake_sources_(request.source, request.build, std::move(request.changes)),
          .presets_reader = loader::local_file_reader(request.source), .location = request.source,
          .message = window_tr("Configuring…"), .kind = tool::LoadKind::Reconfigure, .configure = std::move(logged)});
}

void MainWindow::reconfigure_with_preset(const std::string& preset) {
    load({.source = preset_project_source(source_, presets_->configure_presets(), preset),
          .presets_reader = loader::local_file_reader(source_), .location = source_,
          .message = window_tr("Configuring…"), .kind = tool::LoadKind::Reconfigure, .preset = preset,
          .configure = logged_configure(source_, std::nullopt, {}, preset)});
}

void MainWindow::set_loading(bool loading) {
    ui_.action_new_project->setEnabled(!loading);
    ui_.action_open->setEnabled(!loading);
    ui_.action_open_read_only->setEnabled(!loading);
    const auto state = tools_.state();
    configuration_panel_->set_state({.project_open = state.loaded, .read_only = state.read_only, .loading = loading});
}

void MainWindow::finish_loading(const LoadRequest& request, const LoadResult& result,
                                loader::LoadedPresets presets) {
    const auto& location = request.location;
    const auto kind = request.kind;
    statusBar()->clearMessage();
    set_loading(false);
    const auto outcome = load_outcome(result);
    show_outcome(request, result, outcome);
    if (!outcome.shows_project) {
        if (outcome.error_box) {
            show_error(location, kind, result.error().message);
        }
        if (kind == tool::LoadKind::Reconfigure) {
            tools_.reconfigure_failed();
        }
        end_load(prompt_session_, kind, result);
        return;
    }
    read_only_ = result->read_only;
    source_ = read_only_ ? std::filesystem::path{} : location;
    build_folder_ = result->build_folder.value_or(std::filesystem::path{});
    project_ = result->project;
    texts_ = result->texts;
    // The tree names its root row after the folder; a read-only project has no local folder, only a name.
    entries_ = shown_entries(kind, result, entries_);
    const auto location_text = QString::fromStdString(location.string());
    show_loaded(kind, read_only_ ? std::filesystem::path{read_only_project_name(location_text)} : source_, entries_,
                result->configure_failed);
    show_file(read_only_ ? std::filesystem::path{"CMakeLists.txt"} : source_ / "CMakeLists.txt");
    preset_details_panel_->set_cache(result->variables);
    presets_->loaded({.kind = kind, .preset = request.preset, .succeeded = true, .source = source_,
                      .read_only = read_only_, .cmake_command = cmake_command_of(result->variables)},
                     std::move(presets));
    setWindowTitle(read_only_ ? read_only_title(location_text) : window_title(source_, presets_->active()));
    if (outcome.missing_files_box) {
        show_missing_files(result->missing_files);
    }
    set_loading(false);
    end_load(prompt_session_, kind, result);
}

void MainWindow::show_error(const std::filesystem::path& source, tool::LoadKind kind, const std::string& error) {
    show_message(QMessageBox::Critical, load_error_title(kind), load_error_text(source, kind, error));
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
