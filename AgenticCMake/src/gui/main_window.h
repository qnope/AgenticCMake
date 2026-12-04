#pragma once

#include <array>
#include <expected>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include <QMainWindow>
#include <QString>

#include "cmake/cmake_cache.h"
#include "gui/fwd_decls.h"
#include "gui/palette.h"
#include "loader/project_loader.h"
#include "model/project.h"
#include "ui_main_window.h"

class QAction;

namespace agentic_cmake::gui {

// The lines of a file to show in the CMakeLists view; a first line 0 shows the file from its top.
struct FileLocation {
    std::filesystem::path file;
    int first_line = 0;
    int last_line = 0;
    friend bool operator==(const FileLocation&, const FileLocation&) = default;
};

QString window_title(const std::filesystem::path& source);

QString load_error_text(const std::filesystem::path& source, const std::string& error);

// The CMakeLists.txt of a directory of the project, from its top.
FileLocation directory_location(const std::filesystem::path& source, const std::string& directory);

// Reads the text of a file.
using FileReader = std::function<std::string(const std::filesystem::path&)>;

// The lines of the call that defines the target, read with `read`; no line when the loader knows none,
// nothing for an unknown target.
std::optional<FileLocation> definition_location(const model::Project& project, const std::filesystem::path& source,
                                                const std::string& name, const FileReader& read);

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

ThemeMenu theme_menu(std::string_view current_id);

// The palette the user picked, saved in the settings.
Palette choose_palette(QSettings& settings, std::string_view id);

// The palette to apply when the application starts.
Palette startup_palette(const QSettings& settings);

// Applies the palette to the whole application; Fusion, so that every style follows the palette.
void apply_to_application(const Palette& palette);

// Loads a project from its source folder and an optional build folder, configured with the changes.
using LoadResult = std::expected<loader::LoadedProject, std::string>;
using ProjectLoader = std::function<LoadResult(const std::filesystem::path&,
                                               const std::optional<std::filesystem::path>&,
                                               const std::vector<cmake::CacheEntry>&)>;

// What "Configure" loads again: the current project, in its build folder, with the pending changes.
struct ReconfigureRequest {
    std::filesystem::path source;
    std::filesystem::path build;
    std::vector<cmake::CacheEntry> changes;
};

ReconfigureRequest reconfigure_request(const std::filesystem::path& source, const std::filesystem::path& build,
                                       std::vector<cmake::CacheEntry> changes);

// The pending changes stay when the load fails; a loaded project shows its new cache instead.
bool keeps_pending_changes(const LoadResult& result);

// The main window: the CMakeLists view in the centre, the panels in docks, the selection linked between them.
class MainWindow : public QMainWindow {
public:
    explicit MainWindow(ProjectLoader loader = default_loader(), QWidget* parent = nullptr);

    // Loads the project in the background; the panels change only when it succeeds.
    void open_project(const std::filesystem::path& source, const std::optional<std::filesystem::path>& build);

    // Applies the palette to the application and the graph, and checks its menu entry.
    void apply_palette(const Palette& palette);

    [[nodiscard]] ProjectTreePanel& tree_panel() const;
    [[nodiscard]] DependencyGraphPanel& graph_panel() const;
    [[nodiscard]] VariablesPanel& variables_panel() const;
    [[nodiscard]] CMakeFileView& file_view() const;

private:
    static constexpr int TreeDockWidth = 260;
    static constexpr int RightDocksWidth = 460;
    static constexpr int GraphDockHeight = 440;
    static constexpr int VariablesDockHeight = 300;

    static ProjectLoader default_loader();

    // The actions of View > Theme, in the order of built_in_palettes().
    [[nodiscard]] std::array<QAction*, 3> theme_actions() const;

    void connect_theme_menu();
    void ask_project();
    void load(const std::filesystem::path& source, const std::optional<std::filesystem::path>& build,
              std::vector<cmake::CacheEntry> changes);
    void reconfigure(std::vector<cmake::CacheEntry> changes);
    void finish_loading(const std::filesystem::path& source, const LoadResult& result);
    void show_error(const std::filesystem::path& source, const std::string& error);
    void show_directory(const std::string& path);
    void show_definition(const std::string& name);

    Ui::MainWindow ui_;
    ProjectLoader loader_;
    CMakeFileView* file_view_;
    ProjectTreePanel* tree_panel_;
    DependencyGraphPanel* graph_panel_;
    VariablesPanel* variables_panel_;
    std::filesystem::path source_;
    std::filesystem::path build_folder_;
    model::Project project_;
    std::jthread worker_;
};

}  // namespace agentic_cmake::gui
