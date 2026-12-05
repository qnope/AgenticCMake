#include "gui/presets_controller.h"

#include <utility>

#include <QCoreApplication>

#include "gui/output_panel.h"
#include "gui/preset_details_panel.h"
#include "gui/presets_panel.h"
#include "loader/file_fetcher.h"

namespace agentic_cmake::gui {

namespace {

QString controller_tr(const char* text) { return QCoreApplication::translate("PresetsController", text); }

}  // namespace

PresetsController::PresetsController(PresetsPanel& panel, PresetDetailsPanel& details, OutputPanel& output,
                                     model::CommandStack& stack, Hooks hooks)
    : panel_{panel},
      details_{details},
      output_{output},
      stack_{stack},
      hooks_{std::move(hooks)},
      runner_{[this](std::string chunk) { output_.append(std::move(chunk)); },
              [this](int exit_code) { command_finished(exit_code); }} {
    connect_panels();
}

void PresetsController::loaded(const ProjectLoad& load, loader::LoadedPresets presets) {
    if (!load.succeeded) {
        return;
    }
    state_ = after_load(std::move(state_), load);
    presets_ = std::move(presets);
    editor_.reset();
    if (!state_.read_only) {
        editor_ = std::make_unique<model::PresetEditor>(
            stack_, model::disk_presets_storage(state_.source / loader::PresetsFileName),
            [this] { reload_presets(); },
            [this](const std::string& error) {
                hooks_.show_error(controller_tr("Cannot edit the presets"), QString::fromStdString(error));
            });
    }
    panel_.set_read_only(state_.read_only);
    details_.set_read_only(state_.read_only);
    show_presets();
}

const std::string& PresetsController::active() const { return state_.active; }

const std::vector<loader::SourcedPreset>& PresetsController::configure_presets() const {
    return presets_.of(presets::PresetKind::Configure);
}

void PresetsController::connect_panels() {
    panel_.on_select([this](const std::optional<model::PresetEntry>& entry) {
        if (entry) {
            details_.show_preset(panel_.entries(), entry->kind, entry->preset.name);
            if (hooks_.details_shown) {
                hooks_.details_shown();
            }
        } else {
            details_.clear();
        }
    });
    panel_.on_use([this](presets::PresetKind kind, const std::string& name) { use(kind, name); });
    panel_.on_add([this](presets::PresetKind kind, const std::string& name) {
        if (editor_) {
            report(editor_->add(kind, name));
            panel_.select_preset(kind, name);
        }
    });
    panel_.on_rename([this](presets::PresetKind kind, const std::string& old_name, const std::string& new_name) {
        if (editor_) {
            report(editor_->rename(kind, old_name, new_name));
            panel_.select_preset(kind, new_name);
        }
    });
    panel_.on_remove([this](presets::PresetKind kind, const std::string& name) {
        if (editor_) {
            report(editor_->remove(kind, name));
        }
    });
    details_.on_field_change([this](const presets::FieldChange& change) {
        if (editor_) {
            report(editor_->set_field(change));
        }
    });
}

void PresetsController::use(presets::PresetKind kind, const std::string& name) {
    const auto action = preset_use(state_, kind, name);
    state_ = after_use(std::move(state_), action);
    if (const auto* configure = std::get_if<ConfigureWithPreset>(&action)) {
        hooks_.configure_with(configure->name);
    } else if (const auto* run = std::get_if<RunPreset>(&action)) {
        panel_.set_running(true);
        output_.start(run->command);
        runner_.start(run->command);
    }
}

void PresetsController::command_finished(int exit_code) {
    state_ = after_command(std::move(state_));
    output_.finish(exit_code);
    panel_.set_running(false);
}

void PresetsController::reload_presets() {
    if (!state_.read_only && !state_.source.empty()) {
        presets_ = loader::load_presets(loader::local_file_reader(state_.source));
        show_presets();
    }
}

void PresetsController::show_presets() { panel_.show_presets(presets_, state_.active); }

void PresetsController::report(const model::PresetEditor::Result& result) {
    if (!result) {
        hooks_.show_error(controller_tr("Cannot edit the presets"), QString::fromStdString(result.error()));
    }
}

}  // namespace agentic_cmake::gui
