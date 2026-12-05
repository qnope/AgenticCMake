#include "gui/presets_panel.h"

#include <utility>

#include <QCoreApplication>
#include <QInputDialog>
#include <QItemSelectionModel>
#include <QMessageBox>
#include <QPushButton>
#include <QTreeView>

#include <nlohmann/json.hpp>

#include "gui/new_preset_dialog.h"
#include "gui/preset_details_panel.h"

namespace agentic_cmake::gui {

namespace {

using presets::PresetKind;

QString translated(const char* text) { return QCoreApplication::translate("PresetsPanel", text); }

bool is_hidden(const model::PresetEntry& entry) {
    const auto hidden = entry.preset.fields.find("hidden");
    return hidden != entry.preset.fields.end() && hidden->is_boolean() && hidden->get<bool>();
}

const char* kind_title(PresetKind kind) {
    switch (kind) {
    case PresetKind::Configure:
        return QT_TRANSLATE_NOOP("PresetsPanel", "Configure preset \"%1\"");
    case PresetKind::Build:
        return QT_TRANSLATE_NOOP("PresetsPanel", "Build preset \"%1\"");
    case PresetKind::Test:
        return QT_TRANSLATE_NOOP("PresetsPanel", "Test preset \"%1\"");
    case PresetKind::Package:
        return QT_TRANSLATE_NOOP("PresetsPanel", "Package preset \"%1\"");
    case PresetKind::Workflow:
        return QT_TRANSLATE_NOOP("PresetsPanel", "Workflow preset \"%1\"");
    }
    return "%1";
}

}  // namespace

PresetSelection preset_selection(const model::PresetsListModel& model, const QModelIndex& index) {
    const auto* entry = model.entry(index);
    if (entry == nullptr) {
        return {};
    }
    return {.selected = true, .hidden = is_hidden(*entry), .in_presets_file = entry->file == loader::PresetsFileName};
}

PresetButtons preset_buttons(const PresetSelection& selection, PresetsMode mode) {
    if (mode.read_only) {
        return {};
    }
    const bool editable = selection.selected && selection.in_presets_file;
    return {.use = selection.selected && !selection.hidden && !mode.running,
            .add = true,
            .rename = editable,
            .remove = editable};
}

QString preset_title(PresetKind kind, std::string_view name) {
    return translated(kind_title(kind)).arg(QString::fromUtf8(name.data(), static_cast<qsizetype>(name.size())));
}

QString delete_confirmation_text(PresetKind kind, std::string_view name,
                                 const std::vector<presets::PresetReference>& references) {
    QString text = translated(QT_TRANSLATE_NOOP("PresetsPanel", "Delete the %1?")).arg(preset_title(kind, name));
    if (references.empty()) {
        return text;
    }
    text += "\n\n" + translated(QT_TRANSLATE_NOOP("PresetsPanel", "These presets reference it and lose their "
                                                                  "reference (or are deleted with it):"));
    for (const auto& reference : references) {
        text += "\n- " + preset_title(reference.kind, reference.name);
    }
    return text;
}

QString delete_confirmation(std::string_view presets_text, PresetKind kind, std::string_view name) {
    const auto references = presets::preset_references(presets_text, kind, name);
    return delete_confirmation_text(kind, name, references.value_or(std::vector<presets::PresetReference>{}));
}

PresetsPanelState presets_panel_state(PresetsFileState state) {
    if (state.has_presets_file) {
        return {.list = true};
    }
    return {.no_presets = true, .create = !state.read_only};
}

std::vector<model::PresetEntry> preset_entries(const loader::LoadedPresets& loaded) {
    std::vector<model::PresetEntry> entries;
    for (const auto kind : presets::AllPresetKinds) {
        for (const auto& sourced : loaded.of(kind)) {
            entries.push_back({.kind = kind, .preset = sourced.preset, .file = sourced.file});
        }
    }
    return entries;
}

PresetsPanel::PresetsPanel(QWidget* parent) : QWidget(parent) {
    ui_.setupUi(this);
    ui_.tree->setItemDelegate(new PresetDelegate(ui_.tree));
    connect_buttons();
    show_model(std::nullopt);
}

PresetsPanel::~PresetsPanel() = default;

void PresetsPanel::show_presets(loader::LoadedPresets loaded, std::string active_configure) {
    const auto kept = selected_entry();
    loaded_ = std::move(loaded);
    entries_ = preset_entries(loaded_);
    active_configure_ = std::move(active_configure);
    show_model(kept);
}

void PresetsPanel::set_active_preset(std::string active_configure) {
    active_configure_ = std::move(active_configure);
    show_model(selected_entry());
}

void PresetsPanel::select_preset(PresetKind kind, const std::string& name) {
    const auto index = model_->find_preset(kind, name);
    ui_.tree->selectionModel()->setCurrentIndex(index, QItemSelectionModel::ClearAndSelect);
}

void PresetsPanel::set_read_only(bool read_only) {
    mode_.read_only = read_only;
    show_model(selected_entry());
}

void PresetsPanel::set_running(bool running) {
    mode_.running = running;
    update_buttons();
}

const std::vector<model::PresetEntry>& PresetsPanel::entries() const { return entries_; }

void PresetsPanel::on_use(PresetCallback callback) { use_ = std::move(callback); }

void PresetsPanel::on_add(PresetCallback callback) { add_ = std::move(callback); }

void PresetsPanel::on_rename(RenameCallback callback) { rename_ = std::move(callback); }

void PresetsPanel::on_remove(PresetCallback callback) { remove_ = std::move(callback); }

void PresetsPanel::on_select(SelectCallback callback) { select_ = std::move(callback); }

// A new model replaces the shown one; the preset `kept` stays selected when it is still there.
void PresetsPanel::show_model(const std::optional<model::PresetEntry>& kept) {
    auto model = std::make_unique<model::PresetsListModel>(entries_, active_configure_);
    replace_model(*ui_.tree, model.get());
    model_ = std::move(model);
    ui_.tree->expandAll();
    connect(ui_.tree->selectionModel(), &QItemSelectionModel::currentChanged, this, [this] { selection_changed(); });
    const auto state = presets_panel_state({.has_presets_file = loaded_.presets_text.has_value(),
                                            .read_only = mode_.read_only});
    ui_.pages->setCurrentWidget(state.list ? ui_.list_page : ui_.empty_page);
    ui_.create->setVisible(state.create);
    if (kept) {
        select_preset(kept->kind, kept->preset.name);
    }
    selection_changed();
}

void PresetsPanel::connect_buttons() {
    connect(ui_.use, &QPushButton::clicked, this, [this] {
        if (const auto entry = selected_entry(); entry && use_) {
            use_(entry->kind, entry->preset.name);
        }
    });
    connect(ui_.add, &QPushButton::clicked, this, [this] { ask_new_preset(); });
    connect(ui_.create, &QPushButton::clicked, this, [this] { ask_new_preset(); });
    connect(ui_.rename, &QPushButton::clicked, this, [this] { ask_rename(); });
    connect(ui_.remove, &QPushButton::clicked, this, [this] { ask_remove(); });
}

void PresetsPanel::update_buttons() {
    const auto buttons = preset_buttons(preset_selection(*model_, ui_.tree->currentIndex()), mode_);
    ui_.use->setEnabled(buttons.use);
    ui_.add->setEnabled(buttons.add);
    ui_.rename->setEnabled(buttons.rename);
    ui_.remove->setEnabled(buttons.remove);
}

void PresetsPanel::selection_changed() {
    update_buttons();
    if (select_) {
        select_(selected_entry());
    }
}

std::optional<model::PresetEntry> PresetsPanel::selected_entry() const {
    if (!model_) {
        return std::nullopt;
    }
    const auto* entry = model_->entry(ui_.tree->currentIndex());
    return entry != nullptr ? std::optional{*entry} : std::nullopt;
}

void PresetsPanel::ask_new_preset() {
    NewPresetDialog dialog({.entries = entries_, .presets_text = loaded_.presets_text.value_or("")}, this);
    if (dialog.exec() == QDialog::Accepted && add_) {
        add_(dialog.kind(), dialog.name());
    }
}

void PresetsPanel::ask_rename() {
    const auto entry = selected_entry();
    if (!entry) {
        return;
    }
    const auto old_name = QString::fromStdString(entry->preset.name);
    const auto label = tr("New name of the %1:").arg(preset_title(entry->kind, entry->preset.name));
    bool accepted = false;
    const auto new_name =
        QInputDialog::getText(this, tr("Rename preset"), label, QLineEdit::Normal, old_name, &accepted).trimmed();
    if (accepted && !new_name.isEmpty() && new_name != old_name && rename_) {
        rename_(entry->kind, entry->preset.name, new_name.toStdString());
    }
}

void PresetsPanel::ask_remove() {
    const auto entry = selected_entry();
    if (!entry) {
        return;
    }
    const auto question = delete_confirmation(loaded_.presets_text.value_or(""), entry->kind, entry->preset.name);
    if (QMessageBox::question(this, tr("Delete preset"), question) == QMessageBox::Yes && remove_) {
        remove_(entry->kind, entry->preset.name);
    }
}

}  // namespace agentic_cmake::gui
