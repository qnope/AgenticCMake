#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include <QString>

#include "gui/fwd_decls.h"
#include "gui/preset_command_runner.h"
#include "gui/presets_use.h"
#include "loader/presets_loader.h"
#include "model/fwd_decls.h"
#include "presets/cache_variable_edit.h"
#include "presets/preset_edits.h"
#include "tool/fwd_decls.h"

namespace agentic_cmake::gui {

// The edits of the Presets panel and of the preset details panel, each made through the tools; a refused edit
// calls `refused` with its message.
struct PresetEditHooks {
    std::function<void(presets::PresetKind kind, const std::string& name)> add;
    std::function<void(presets::PresetKind kind, const std::string& old_name, const std::string& new_name)> rename;
    std::function<void(presets::PresetKind kind, const std::string& name)> remove;
    std::function<void(const presets::FieldChange& change)> set_field;
    // Whether the add, edit or rename of the cache variable was made.
    std::function<bool(const presets::CacheVariableChange& change)> set_cache_variable;
    std::function<void(const std::string& preset, const std::string& name)> remove_cache_variable;
};

PresetEditHooks preset_edit_hooks(tool::ProjectTools& tools, std::function<void(const std::string&)> refused);

// "Configure" without an active configure preset: the source folder configured into its current build folder.
struct ConfigureIntoBuild {
    std::filesystem::path source;
    std::filesystem::path build;

    bool operator==(const ConfigureIntoBuild&) const = default;
};

// What "Configure" of the panel "Configuration and output" does.
using ConfigureAgain = std::variant<ConfigureWithPreset, ConfigureIntoBuild>;

// "Configure": with the active configure preset `active` when there is one, else `source` into `build`.
ConfigureAgain configure_again(std::string_view active, const std::filesystem::path& source,
                               const std::filesystem::path& build);

// The presets of the main window: shows the presets of the project in the Presets panel and the selected one in
// the details panel, makes their edits through the tools, and runs "Use": a configure preset asks the window to
// configure the project again with it, the other kinds run their command into the Log tab.
class PresetsController {
public:
    struct Hooks {
        // Configures the project again with the configure preset, in the background.
        std::function<void(const std::string& preset)> configure_with;
        // Shows the error box.
        std::function<void(const QString& title, const QString& text)> show_error;
        // The details panel shows a newly selected preset: its dock is raised in case it is tabified.
        std::function<void()> details_shown;
    };

    PresetsController(PresetsPanel& panel, PresetDetailsPanel& details, ConfigurationPanel& output,
                      tool::ProjectTools& tools, Hooks hooks);

    // A load of the project ended; `presets` are those read with it, used only when it succeeded.
    void loaded(const ProjectLoad& load, loader::LoadedPresets presets);

    // The tools wrote the presets file: the panels show it again.
    void presets_changed();

    // The configure preset the project is configured with, empty for none.
    [[nodiscard]] const std::string& active() const;
    // The configure presets of the project.
    [[nodiscard]] const std::vector<loader::SourcedPreset>& configure_presets() const;

private:
    void connect_panels();
    void use(presets::PresetKind kind, const std::string& name);
    void command_finished(int exit_code);
    void show_presets();

    PresetsPanel& panel_;
    PresetDetailsPanel& details_;
    ConfigurationPanel& output_;
    Hooks hooks_;
    PresetEditHooks edits_;
    PresetsState state_;
    loader::LoadedPresets presets_;
    PresetCommandRunner runner_;
};

}  // namespace agentic_cmake::gui
