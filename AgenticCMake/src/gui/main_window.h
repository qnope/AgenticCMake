#pragma once

#include <array>
#include <expected>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include <QMainWindow>
#include <QMessageBox>
#include <QString>

#include "ai/prompt_session.h"
#include "ai/tool_catalog.h"
#include "cmake/cmake_cache.h"
#include "cmake/configure_command.h"
#include "gui/configuration_actions.h"
#include "gui/fwd_decls.h"
#include "gui/palette.h"
#include "gui/read_only_open.h"
#include "gui/view_menu.h"
#include "loader/file_fetcher.h"
#include "loader/presets_loader.h"
#include "loader/project_source.h"
#include "model/project.h"
#include "tool/project_tools.h"
#include "ui_main_window.h"

class QAction;

namespace agentic_cmake::gui {

QString window_title(const std::filesystem::path& source);

// The title of the box that says why a project could not be opened or configured again.
QString load_error_title(tool::LoadKind kind);

// The text of that box: what could not be done with the project in `source`, then the error of cmake.
QString load_error_text(const std::filesystem::path& source, tool::LoadKind kind, const std::string& error);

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

// A load of the project in the background: its source, the reader of its presets files, its location (the
// source folder, or the path or URL opened read-only), the status message, the configure preset it uses, and
// the command line of its configure that the Log tab shows (none for a project read without cmake).
struct LoadRequest {
    std::shared_ptr<const loader::ProjectSource> source;
    loader::FileReader presets_reader;
    std::filesystem::path location;
    QString message;
    tool::LoadKind kind = tool::LoadKind::Open;
    std::optional<std::string> preset = std::nullopt;
    std::optional<cmake::ConfigureCommand> configure = std::nullopt;
};

// The factory of the prompt session: an OpenAiProvider with the configuration read from the environment.
ai::PromptSession::ProviderFactory prompt_provider_factory();

// Tells the prompt session that a load of the project starts, then starts it: a tool call that starts a load gives
// its result only when the load ended.
void start_load(ai::PromptSession& session, const std::function<void()>& start);

// Tells the prompt session that a load of the project ended: its kind, and its error when it failed. On success it
// is called after the tools got the project.
void end_load(ai::PromptSession& session, tool::LoadKind kind, const LoadResult& result);

// The source that configures a project from its source folder and an optional build folder, with the changes.
using CMakeSourceFactory = std::function<std::unique_ptr<loader::ProjectSource>(
    const std::filesystem::path&, const std::optional<std::filesystem::path>&, std::vector<cmake::CacheEntry>)>;

// What "Configure" loads again: the current project, in its build folder, with the pending changes.
struct ReconfigureRequest {
    std::filesystem::path source;
    std::filesystem::path build;
    std::vector<cmake::CacheEntry> changes;
};

ReconfigureRequest reconfigure_request(const std::filesystem::path& source, const std::filesystem::path& build,
                                       std::vector<cmake::CacheEntry> changes);

// The folders a project is opened with: its source folder and its build folder, none to let the loader configure
// `<source>/build` like File > Open of a source folder that has no build folder yet.
struct ProjectFolders {
    std::filesystem::path source;
    std::optional<std::filesystem::path> build;
};

// Writes the files of a new project (name, parent folder), or says why it cannot.
using NewProjectWriter =
    std::function<std::expected<void, std::string>(std::string_view, const std::filesystem::path&)>;

// The writer of File > New project…: the new_project tool.
NewProjectWriter new_project_writer(tool::ProjectTools& tools);

// Writes the new project `name` in `<parent>/<name>` and gives the folders to open it with: no build folder yet,
// so the loader configures `<parent>/<name>/build`; when writing fails, nothing is to be opened and the error is given.
std::expected<ProjectFolders, std::string> create_new_project(std::string_view name,
                                                              const std::filesystem::path& parent,
                                                              const NewProjectWriter& write);

QString new_project_error_text(const std::filesystem::path& folder, const std::string& error);

// Edit > Add namespace… is enabled only on a loaded project that is not read-only.
bool add_namespace_enabled(const tool::ToolsState& state);

// Asks the namespace, offering the project name; nothing when the user cancels.
using NamespaceAsker = std::function<std::optional<std::string>(std::string_view project_name)>;

// Edit > Add namespace…: asks the namespace with the name of the pending project, then adds it with the tools;
// a cancelled question changes nothing, a refused namespace gives the message of the error box.
tool::ProjectTools::Done ask_namespace(tool::ProjectTools& tools, const NamespaceAsker& ask);

// The title of the error box of a refused namespace.
QString add_namespace_error_title();

// The main window: the CMakeLists view in the centre, the panels in docks, the selection linked between them.
// Every edit of the project goes through its ProjectTools, whose one stack Edit > Undo and Redo follow, cleared
// when a project is opened or created; the tree and the graph show the pending project of the tools, and their
// reconfigure ("Apply", "Configure" and their undo) runs in the background.
class MainWindow : public QMainWindow {
public:
    explicit MainWindow(CMakeSourceFactory cmake_sources = default_cmake_sources(), QWidget* parent = nullptr);
    MainWindow(const MainWindow&) = delete;
    MainWindow& operator=(const MainWindow&) = delete;
    MainWindow(MainWindow&&) = delete;
    MainWindow& operator=(MainWindow&&) = delete;
    ~MainWindow() override;

    // Loads the project in the background; the panels change only when it succeeds.
    void open_project(const std::filesystem::path& source, const std::optional<std::filesystem::path>& build);

    // Reads the project at a local CMakeLists.txt or a URL in the background, without cmake, and shows it
    // read-only.
    void open_read_only(const QString& location);

    // Applies the palette to the application and the graph, and checks its menu entry.
    void apply_palette(const Palette& palette);

    [[nodiscard]] ProjectTreePanel& tree_panel() const;
    [[nodiscard]] DependencyGraphPanel& graph_panel() const;
    [[nodiscard]] VariablesPanel& variables_panel() const;
    [[nodiscard]] CMakeFileView& file_view() const;
    [[nodiscard]] TargetDetailsPanel& target_panel() const;
    [[nodiscard]] PresetsPanel& presets_panel() const;

private:
    static constexpr int TreeDockWidth = 260;
    static constexpr int RightDocksWidth = 460;
    static constexpr int GraphDockHeight = 440;
    static constexpr int VariablesDockHeight = 300;

    static CMakeSourceFactory default_cmake_sources();

    // The docks of the panels, in the order of the View menu (view_menu.h).
    [[nodiscard]] std::array<QDockWidget*, PanelCount> docks() const;

    // The actions of View > Theme, in the order of built_in_palettes().
    [[nodiscard]] std::array<QAction*, 3> theme_actions() const;

    // Puts the panels in the centre and in their docks.
    void place_panels();
    void connect_theme_menu();
    void connect_panels();
    void connect_presets();
    // main_window_configuration.cpp: the panel "Configuration and output" and the panel entries of View.
    void connect_configuration();
    void connect_view_menu();
    // "Configure": with the active configure preset, else into the build folder (configure_again).
    void configure_project();
    // "Clean configuration": asks to confirm, cleans the build folder, then configures.
    void ask_clean();
    // Shows the problems, the Log and the status of a load that ended.
    void show_outcome(const LoadRequest& request, const LoadResult& result, const LoadOutcome& outcome);
    void show_problems(std::vector<cmake::CMakeMessage> problems, bool raise);
    // main_window_prompt.cpp: puts the prompt panel in its dock, tabbed with "Configuration and output".
    void place_prompt_panel();
    // main_window_editing.cpp: the tools, their panels and the edit actions.
    [[nodiscard]] tool::ProjectToolsCallbacks tools_callbacks();
    void connect_editing();
    void update_edit_actions();
    // The actions of the Qt menu, in the order of qt_menu_actions().
    [[nodiscard]] std::array<QAction*, 3> qt_actions() const;
    // The Qt menu: its project switches, checked and enabled as the tools give them.
    void connect_qt_menu();
    void update_qt_menu();
    // Adds the warnings of the pending edits not shown yet to the Log tab.
    void show_new_warnings(const std::vector<std::string>& warnings);
    // Gives the project just loaded, with its cache entries and whether its configure failed, to the tools, and
    // shows it.
    void show_loaded(tool::LoadKind kind, const std::filesystem::path& tree_folder,
                     const std::vector<cmake::CacheEntry>& entries, bool configure_failed);
    // Shows the pending project of the tools, or the loaded one without session, in the tree and the graph.
    void show_pending();
    // Shows the cache entries just loaded, with the values still pending.
    void show_variables(const std::vector<cmake::CacheEntry>& entries);
    // Shows the error box of a refused edit.
    void report(const QString& title, const tool::ProjectTools::Done& done);
    void tree_action(TreeAction action, const std::string& value);
    tool::ProjectTools::Done ask_new_target(const std::string& directory);
    tool::ProjectTools::Done ask_directory_condition(const std::string& directory);
    void ask_project();
    void ask_new_project();
    void ask_read_only_project();
    // Loads the project and its presets in the background.
    void load(LoadRequest request);
    void reconfigure(std::vector<cmake::CacheEntry> changes);
    // Configures the project again with the configure preset `preset`, in the background.
    void reconfigure_with_preset(const std::string& preset);
    void set_loading(bool loading);
    void finish_loading(const LoadRequest& request, const LoadResult& result, loader::LoadedPresets presets);
    void show_error(const std::filesystem::path& source, tool::LoadKind kind, const std::string& error);
    // Opens a box with the message, closed and deleted by its OK button.
    void show_message(QMessageBox::Icon icon, const QString& title, const QString& text);
    void show_missing_files(const std::vector<loader::MissingFile>& missing_files);
    void show_file(const std::filesystem::path& file);
    void show_directory(const std::string& path);
    void show_definition(const std::string& name);

    Ui::MainWindow ui_;
    CMakeSourceFactory cmake_sources_;
    CMakeFileView* file_view_;
    ProjectTreePanel* tree_panel_;
    DependencyGraphPanel* graph_panel_;
    VariablesPanel* variables_panel_;
    TargetDetailsPanel* target_panel_;
    PresetsPanel* presets_panel_;
    PresetDetailsPanel* preset_details_panel_;
    ConfigurationPanel* configuration_panel_;
    std::filesystem::path source_;
    std::filesystem::path build_folder_;
    // The cache entries shown, kept by a reconfigure whose configure failed.
    std::vector<cmake::CacheEntry> entries_;
    model::Project project_;
    loader::FileTexts texts_;
    // The folder the tree names its root row after.
    std::filesystem::path tree_folder_;
    bool read_only_ = false;
    // The warnings of the pending edits that the Log tab shows.
    std::vector<std::string> shown_warnings_;
    tool::ProjectTools tools_{tools_callbacks()};
    // After the tools, which it edits through.
    std::unique_ptr<PresetsController> presets_;
    // After the tools, which its tool calls edit through; it outlives the prompt panel, deleted by ~MainWindow.
    ai::ToolCatalog catalog_;
    ai::PromptSession prompt_session_{tools_, catalog_, prompt_provider_factory()};
    std::jthread worker_;
};

}  // namespace agentic_cmake::gui
