#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <QString>
#include <QWidget>

#include "gui/fwd_decls.h"
#include "loader/presets_loader.h"
#include "model/presets_list_model.h"
#include "presets/preset_references.h"
#include "ui_presets_panel.h"

namespace agentic_cmake::gui {

// The row selected in the presets list: a preset or not (a kind row, or no row), whether it is hidden, and
// whether it comes from CMakePresets.json rather than from an included file.
struct PresetSelection {
    bool selected = false;
    bool hidden = false;
    bool in_presets_file = false;

    friend bool operator==(const PresetSelection&, const PresetSelection&) = default;
};

PresetSelection preset_selection(const model::PresetsListModel& model, const QModelIndex& index);

// The mode of the panel: a project opened read-only, a preset command running.
struct PresetsMode {
    bool read_only = false;
    bool running = false;
};

// Which buttons of the panel are enabled.
struct PresetButtons {
    bool use = false;
    bool add = false;
    bool rename = false;
    bool remove = false;

    friend bool operator==(const PresetButtons&, const PresetButtons&) = default;
};

// In a normal project: "Use" for a selected preset that is not hidden, while no command runs; "New…" always;
// "Rename…" and "Delete" for a preset of CMakePresets.json. In read-only mode: none.
PresetButtons preset_buttons(const PresetSelection& selection, PresetsMode mode);

// The preset for the user, such as `Build preset "fast"`.
QString preset_title(presets::PresetKind kind, std::string_view name);

// The question asked before the preset is deleted, with the list of the presets that reference it.
QString delete_confirmation_text(presets::PresetKind kind, std::string_view name,
                                 const std::vector<presets::PresetReference>& references);

// The question asked before the preset is deleted, with the presets of the text of CMakePresets.json that
// reference it.
QString delete_confirmation(std::string_view presets_text, presets::PresetKind kind, std::string_view name);

struct PresetsFileState {
    bool has_presets_file = false;
    bool read_only = false;
};

// What the panel shows: the list, or "No presets" and, in a normal project, "Create a preset".
struct PresetsPanelState {
    bool list = false;
    bool no_presets = false;
    bool create = false;

    friend bool operator==(const PresetsPanelState&, const PresetsPanelState&) = default;
};

PresetsPanelState presets_panel_state(PresetsFileState state);

// The presets of the project, kind by kind, each with the file it comes from.
std::vector<model::PresetEntry> preset_entries(const loader::LoadedPresets& loaded);

// The "Presets" panel: the list of the presets, the buttons "Use", "New…", "Rename…" and "Delete", or "No presets"
// and "Create a preset" without CMakePresets.json. The buttons ask their action to the callbacks; "Delete" asks
// for confirmation first, "New…" and "Create a preset" ask the kind and the name, "Rename…" the new name.
class PresetsPanel : public QWidget {
public:
    using PresetCallback = std::function<void(presets::PresetKind kind, const std::string& name)>;
    using RenameCallback =
        std::function<void(presets::PresetKind kind, const std::string& old_name, const std::string& new_name)>;
    // The selected preset, none for a kind row or no row.
    using SelectCallback = std::function<void(const std::optional<model::PresetEntry>& entry)>;

    explicit PresetsPanel(QWidget* parent = nullptr);
    ~PresetsPanel() override;

    // Shows the presets, the active configure preset in bold; the selected preset stays selected.
    void show_presets(loader::LoadedPresets loaded, std::string active_configure = {});
    // The configure preset the project was configured with, in bold; empty for none.
    void set_active_preset(std::string active_configure);
    void select_preset(presets::PresetKind kind, const std::string& name);
    void set_read_only(bool read_only);
    // While a command runs, "Use" is disabled.
    void set_running(bool running);
    // The presets shown, kind by kind.
    [[nodiscard]] const std::vector<model::PresetEntry>& entries() const;

    void on_use(PresetCallback callback);
    void on_add(PresetCallback callback);
    void on_rename(RenameCallback callback);
    void on_remove(PresetCallback callback);
    void on_select(SelectCallback callback);

private:
    void show_model(const std::optional<model::PresetEntry>& kept);
    void connect_buttons();
    void update_buttons();
    void selection_changed();
    [[nodiscard]] std::optional<model::PresetEntry> selected_entry() const;
    void ask_new_preset();
    void ask_rename();
    void ask_remove();

    Ui::PresetsPanel ui_;
    std::unique_ptr<model::PresetsListModel> model_;
    loader::LoadedPresets loaded_;
    std::vector<model::PresetEntry> entries_;
    std::string active_configure_;
    PresetsMode mode_;
    PresetCallback use_;
    PresetCallback add_;
    RenameCallback rename_;
    PresetCallback remove_;
    SelectCallback select_;
};

}  // namespace agentic_cmake::gui
