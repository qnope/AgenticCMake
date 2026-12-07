#include "gui/presets_controller.h"

#include <utility>

#include <QCoreApplication>

#include "gui/configuration_panel.h"
#include "gui/preset_details_panel.h"
#include "gui/presets_panel.h"
#include "loader/file_fetcher.h"
#include "tool/project_tools.h"

namespace agentic_cmake::gui {

namespace {

QString controller_tr(const char* text) { return QCoreApplication::translate("PresetsController", text); }

}  // namespace

PresetEditHooks preset_edit_hooks(tool::ProjectTools& tools, std::function<void(const std::string&)> refused) {
    const auto report = [refused = std::move(refused)](const tool::ProjectTools::Done& done) {
        if (!done && refused) {
            refused(done.error());
        }
        return done.has_value();
    };
    return {.add = [&tools, report](presets::PresetKind kind,
                                    const std::string& name) { report(tools.add_preset(kind, name)); },
            .rename = [&tools, report](presets::PresetKind kind, const std::string& old_name,
                                       const std::string& new_name) {
                report(tools.rename_preset(kind, old_name, new_name));
            },
            .remove = [&tools, report](presets::PresetKind kind,
                                       const std::string& name) { report(tools.remove_preset(kind, name)); },
            .set_field = [&tools, report](const presets::FieldChange& change) {
                report(tools.set_preset_field(change));
            },
            .set_cache_variable = [&tools, report](const presets::CacheVariableChange& change) {
                return report(tools.set_preset_cache_variable(change));
            },
            .remove_cache_variable = [&tools, report](const std::string& preset, const std::string& name) {
                report(tools.remove_preset_cache_variable(preset, name));
            }};
}

ConfigureAgain configure_again(std::string_view active, const std::filesystem::path& source,
                               const std::filesystem::path& build) {
    if (!active.empty()) {
        return ConfigureWithPreset{.name = std::string(active)};
    }
    return ConfigureIntoBuild{.source = source, .build = build};
}

PresetsController::PresetsController(PresetsPanel& panel, PresetDetailsPanel& details, ConfigurationPanel& output,
                                     tool::ProjectTools& tools, Hooks hooks)
    : panel_{panel},
      details_{details},
      output_{output},
      hooks_{std::move(hooks)},
      edits_{preset_edit_hooks(tools,
                               [this](const std::string& error) {
                                   hooks_.show_error(controller_tr("Cannot edit the presets"),
                                                     QString::fromStdString(error));
                               })},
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
        edits_.add(kind, name);
        panel_.select_preset(kind, name);
    });
    panel_.on_rename([this](presets::PresetKind kind, const std::string& old_name, const std::string& new_name) {
        edits_.rename(kind, old_name, new_name);
        panel_.select_preset(kind, new_name);
    });
    panel_.on_remove(edits_.remove);
    details_.on_field_change(edits_.set_field);
    details_.on_cache_variable_change(edits_.set_cache_variable);
    details_.on_cache_variable_remove(edits_.remove_cache_variable);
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

void PresetsController::presets_changed() {
    if (!state_.read_only && !state_.source.empty()) {
        presets_ = loader::load_presets(loader::local_file_reader(state_.source));
        show_presets();
    }
}

void PresetsController::show_presets() { panel_.show_presets(presets_, state_.active); }

}  // namespace agentic_cmake::gui
