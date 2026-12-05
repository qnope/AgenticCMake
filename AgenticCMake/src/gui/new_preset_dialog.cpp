#include "gui/new_preset_dialog.h"

#include <algorithm>
#include <utility>

#include <QCoreApplication>
#include <QPushButton>

#include "presets/preset_edits.h"

namespace agentic_cmake::gui {

namespace {

std::string trimmed(const std::string& text) { return QString::fromStdString(text).trimmed().toStdString(); }

bool is_used(const std::vector<model::PresetEntry>& entries, presets::PresetKind kind, const std::string& name) {
    return std::ranges::any_of(entries, [&](const model::PresetEntry& entry) {
        return entry.kind == kind && entry.preset.name == name;
    });
}

std::string translated(const char* text) {
    return QCoreApplication::translate("NewPresetDialog", text).toStdString();
}

}  // namespace

presets::PresetKind new_preset_kind(int index) {
    return presets::AllPresetKinds.at(static_cast<std::size_t>(std::max(index, 0)));
}

NewPresetValidation new_preset_validation(const NewPresetContext& context, presets::PresetKind kind,
                                          const std::string& name) {
    const auto preset_name = trimmed(name);
    if (preset_name.empty()) {
        return {.ok_enabled = false, .error = translated("Enter the name of the preset.")};
    }
    if (is_used(context.entries, kind, preset_name)) {
        return {.ok_enabled = false, .error = translated("A preset of this kind already has this name.")};
    }
    if (const auto added = presets::add_preset(context.presets_text, kind, preset_name); !added) {
        return {.ok_enabled = false, .error = added.error()};
    }
    return {.ok_enabled = true};
}

NewPresetDialog::NewPresetDialog(NewPresetContext context, QWidget* parent)
    : QDialog(parent), context_(std::move(context)) {
    ui_.setupUi(this);
    connect(ui_.name, &QLineEdit::textChanged, this, [this] { validate(); });
    connect(ui_.kind, &QComboBox::currentIndexChanged, this, [this] { validate(); });
    connect(ui_.buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(ui_.buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    validate();
}

presets::PresetKind NewPresetDialog::kind() const { return new_preset_kind(ui_.kind->currentIndex()); }

std::string NewPresetDialog::name() const { return trimmed(ui_.name->text().toStdString()); }

void NewPresetDialog::validate() {
    const auto validation = new_preset_validation(context_, kind(), name());
    ui_.buttons->button(QDialogButtonBox::Ok)->setEnabled(validation.ok_enabled);
    ui_.error->setText(QString::fromStdString(validation.error));
}

}  // namespace agentic_cmake::gui
