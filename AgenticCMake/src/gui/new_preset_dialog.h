#pragma once

#include <string>
#include <vector>

#include <QDialog>

#include "gui/fwd_decls.h"
#include "model/presets_list_model.h"
#include "presets/presets_file.h"
#include "ui_new_preset_dialog.h"

namespace agentic_cmake::gui {

// The presets a new preset is added to: every preset of the project, and the text of its CMakePresets.json
// (empty when there is no file).
struct NewPresetContext {
    std::vector<model::PresetEntry> entries{};
    std::string presets_text{};
};

// Whether OK may be pressed, and the message shown under the fields when it may not.
struct NewPresetValidation {
    bool ok_enabled = false;
    std::string error{};
};

// The kind at this index of the kind list of the dialog, in the order of the file format.
presets::PresetKind new_preset_kind(int index);

// A name, without its surrounding spaces, that no preset of the kind uses (in CMakePresets.json or an included
// file) and that presets::add_preset accepts; otherwise the reason it is refused.
NewPresetValidation new_preset_validation(const NewPresetContext& context, presets::PresetKind kind,
                                          const std::string& name);

// Asks for the kind and the name of a new preset.
class NewPresetDialog : public QDialog {
public:
    explicit NewPresetDialog(NewPresetContext context, QWidget* parent = nullptr);

    presets::PresetKind kind() const;
    // The name, without its surrounding spaces.
    std::string name() const;

private:
    void validate();

    Ui::NewPresetDialog ui_;
    NewPresetContext context_;
};

}  // namespace agentic_cmake::gui
