#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <QString>

#include "gui/fwd_decls.h"
#include "gui/preset_command_runner.h"
#include "gui/presets_use.h"
#include "loader/presets_loader.h"
#include "model/fwd_decls.h"
#include "model/preset_commands.h"

namespace agentic_cmake::gui {

// The presets of the main window: shows the presets of the project in the Presets panel and the selected one in
// the details panel, turns their edits into commands of the project's stack, and runs "Use": a configure preset
// asks the window to configure the project again with it, the other kinds run their command into the Output panel.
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

    PresetsController(PresetsPanel& panel, PresetDetailsPanel& details, OutputPanel& output,
                      model::CommandStack& stack, Hooks hooks);

    // A load of the project ended; `presets` are those read with it, used only when it succeeded.
    void loaded(const ProjectLoad& load, loader::LoadedPresets presets);

    // The configure preset the project is configured with, empty for none.
    [[nodiscard]] const std::string& active() const;
    // The configure presets of the project.
    [[nodiscard]] const std::vector<loader::SourcedPreset>& configure_presets() const;

private:
    void connect_panels();
    void use(presets::PresetKind kind, const std::string& name);
    void command_finished(int exit_code);
    // Reads the presets of the project from its source folder again, after an edit.
    void reload_presets();
    void show_presets();
    void report(const model::PresetEditor::Result& result);

    PresetsPanel& panel_;
    PresetDetailsPanel& details_;
    OutputPanel& output_;
    model::CommandStack& stack_;
    Hooks hooks_;
    PresetsState state_;
    loader::LoadedPresets presets_;
    // The editor of the CMakePresets.json of a normal project; none in read-only mode.
    std::unique_ptr<model::PresetEditor> editor_;
    PresetCommandRunner runner_;
};

}  // namespace agentic_cmake::gui
