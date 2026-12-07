#pragma once

#include <cstddef>
#include <expected>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "cmake/cmake_cache.h"
#include "model/pending_project.h"
#include "model/project.h"
#include "presets/preset_edits.h"
#include "tool/empty_folder.h"
#include "tool/fwd_decls.h"
#include "tool/option_tools.h"
#include "tool/preset_commands.h"
#include "tool/preset_tools.h"
#include "tool/project_editing.h"
#include "tool/read_tools.h"
#include "tool/target_tools.h"
#include "tool/target_structure_edits.h"
#include "tool/variable_editing.h"

namespace agentic_cmake::tool {

// What ProjectTools asks of the app, which runs cmake.
struct ProjectToolsCallbacks {
    // Reconfigures the project with these variable changes (none for Apply); gives the error message when it fails.
    std::function<std::expected<void, std::string>(const std::vector<cmake::CacheEntry>& changes)> reconfigure;
    // Called after each write of CMakePresets.json, its undo and its redo.
    std::function<void()> presets_changed;
    // Gives an error found after the tool returned: a later undo or redo, a failed reconfigure of Configure.
    std::function<void(const std::string& error)> error;
};

// A project the app loaded, with the entries of its cache.
struct LoadedProject {
    LoadKind kind = LoadKind::Open;
    Project project{};
    std::filesystem::path source_folder{};
    bool read_only = false;
    std::vector<cmake::CacheEntry> cache_entries{};
    // The configure failed: on a reconfigure, the values of the last Configure stay pending.
    bool configure_failed = false;
};

// The storage of the presets file at a path: CMakePresets.json and CMakeUserPresets.json of the source folder.
using PresetsStorageFactory = std::function<PresetsStorage(const std::filesystem::path& file)>;

// The reader of the folders on disk of the project at a source folder, which the move tools use.
using FolderReaderFactory = std::function<FolderReader(const std::filesystem::path& source_folder)>;

// Reads the folders under `source_folder` on disk: the names of their entries and the text of their CMakeLists.txt;
// a folder that cannot be read has none.
FolderReader disk_folder_reader(const std::filesystem::path& source_folder);

// The single entry point of every tool on the loaded project: one method per tool, each giving its result or the
// message of its refusal. Every edit goes on one undo stack. With no project loaded, or a read-only one, every
// modifying tool is refused and changes nothing, except new_project.
class ProjectTools {
public:
    using Done = std::expected<void, std::string>;
    template <typename T>
    using Result = std::expected<T, std::string>;
    using Listener = std::function<void()>;

    explicit ProjectTools(ProjectToolsCallbacks callbacks, PresetsStorageFactory presets_storage = disk_presets_storage,
                          FolderReaderFactory folders = disk_folder_reader);
    ProjectTools(const ProjectTools&) = delete;
    ProjectTools& operator=(const ProjectTools&) = delete;
    ProjectTools(ProjectTools&&) = delete;
    ProjectTools& operator=(ProjectTools&&) = delete;
    ~ProjectTools();

    // A project was loaded: opened, the stack is cleared and the pending variable values dropped; configured
    // again, the stack stays (see ProjectEditing::loaded).
    void loaded(LoadedProject load);
    // A reconfigure failed and loaded no project: the values of the last Configure are pending again.
    void reconfigure_failed();

    // Target tools (TargetTools).
    Done create_target(const NewTarget& request);
    Done delete_target(std::string_view target);
    Done rename_target(std::string_view target, const std::string& new_name);
    Done change_target_type(std::string_view target, TargetType type);
    Done add_value(std::string_view target, SettingCategory category, std::string value, Visibility visibility);
    Done remove_value(std::string_view target, SettingCategory category, std::size_t index);
    Done remove_values(std::string_view target, std::vector<ValueRef> values);
    Done change_value(std::string_view target, SettingCategory category, std::size_t index, std::string value);
    Done change_visibility(std::string_view target, SettingCategory category, std::size_t index,
                           Visibility visibility);
    Done add_source(std::string_view target, const std::string& path);
    Done link_package(std::string_view target, const LinkedPackage& package, Visibility visibility);
    Done add_namespace(std::string_view ns);
    Done link_qt_modules(std::string_view target, const std::vector<std::string>& modules, Visibility visibility,
                         bool add_to_vcpkg);
    Done set_target_auto(std::string_view target, model::QtAuto which, bool on);
    Done set_project_auto(model::QtAuto which, bool on);
    Done set_precompile_reuse(std::string_view target, std::string_view other);
    Done remove_precompile_reuse(std::string_view target);
    Done set_condition(std::string_view target, SettingCategory category, std::size_t index,
                       const ConditionRequest& request);
    Done set_directory_condition(std::string_view source_path, const std::optional<cmake::BlockCondition>& condition);

    // Moves a target to a folder (tool::move_target), or a folder under a new parent (tool::move_folder).
    Done move_target(std::string_view target, std::string_view folder);
    Done move_folder(std::string_view folder, std::string_view new_parent);

    // Option tools (OptionTools).
    Done create_option(const cmake::OptionCall& option);
    Done edit_option(std::string_view name, const cmake::OptionCall& option);
    Done delete_option(std::string_view name);

    // Writes the pending target edits and reconfigures (apply_edits); nothing without pending edits.
    Done apply();
    // Undoes the target edits pushed since the last Apply.
    Done cancel();
    // Undo and redo of the last edit, whatever its kind; refused with "Nothing to undo" / "Nothing to redo".
    Done undo();
    Done redo();

    // Variable tools (VariableEditing).
    Done set_variable(const std::string& name, const std::string& value);
    Done configure_variables();
    Done discard_variables();
    // Undoes the variable edits pushed since the last Configure, then drops the values still pending.
    Done cancel_variables();

    // Preset tools (PresetTools).
    Done add_preset(presets::PresetKind kind, std::string_view name);
    Done rename_preset(presets::PresetKind kind, std::string_view old_name, std::string_view new_name);
    Done remove_preset(presets::PresetKind kind, std::string_view name);
    Done set_preset_field(const presets::FieldChange& change);
    Done set_preset_cache_variable(const presets::CacheVariableChange& change);
    Done remove_preset_cache_variable(std::string_view preset, std::string_view name);

    // Writes the new project `name` in `<parent>/<name>` and gives this folder; allowed in any state.
    Result<std::filesystem::path> new_project(std::string_view name, const std::filesystem::path& parent);
    // The check of new_project, for a form: refuses a bad name or folder with the message new_project gives.
    static Done check_new_project(std::string_view name, const std::filesystem::path& parent);

    // Read tools (read_tools.h); each one but state() is refused when no project is loaded.
    [[nodiscard]] Result<PendingProject> project() const;
    [[nodiscard]] Result<Target> target(std::string_view name) const;
    [[nodiscard]] Result<std::vector<VariableEntry>> variables() const;
    [[nodiscard]] Result<PresetNames> presets() const;
    [[nodiscard]] Result<presets::Json> preset(presets::PresetKind kind, std::string_view name) const;
    [[nodiscard]] ToolsState state() const;

    // For the main window: the session of the editable project (null otherwise), and the listeners of the undo
    // stack, of the pending project (also called when a project is loaded) and of the variable values.
    [[nodiscard]] const EditSession* session() const { return editing_.session(); }
    // The same session, for the Target panel's edits that push their own undo texts.
    [[nodiscard]] EditSession* session() { return editing_.session(); }
    void add_stack_listener(Listener listener);
    void add_pending_listener(Listener listener);
    void add_variables_listener(Listener listener);

private:
    // Refused when no project is loaded or when it is read-only.
    [[nodiscard]] Done check_editable() const;
    [[nodiscard]] Done check_loaded() const;
    // The target tools of the session, once the project is checked editable.
    [[nodiscard]] Result<TargetTools> target_tools();
    [[nodiscard]] Result<OptionTools> option_tools();
    [[nodiscard]] Result<PresetTools*> preset_tools();
    void configure(const std::vector<cmake::CacheEntry>& changes);
    void report(const std::string& error) const;
    void notify_pending() const;

    ProjectToolsCallbacks callbacks_;
    PresetsStorageFactory presets_storage_;
    FolderReaderFactory folders_;
    std::optional<std::filesystem::path> source_folder_;
    bool read_only_ = false;
    // The loaded project, unedited: the project of a read-only project, which has no session.
    PendingProject unedited_{};
    ProjectEditing editing_;
    // The stack of editing_, which the const read tools read.
    CommandStack& stack_;
    // After the stack, whose commands refer to them.
    VariableEditing variables_;
    std::unique_ptr<PresetTools> preset_tools_;
    std::vector<Listener> pending_listeners_;
};

}  // namespace agentic_cmake::tool
