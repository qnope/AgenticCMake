#include "gui/presets_use.h"

#include <algorithm>
#include <utility>

#include <QCoreApplication>

#include "gui/main_window.h"
#include "loader/cmake_project_source.h"
#include "presets/presets_file.h"

namespace agentic_cmake::gui {

PresetUse preset_use(const PresetsState& state, presets::PresetKind kind, std::string_view name) {
    if (state.read_only || state.running || state.source.empty()) {
        return NoUse{};
    }
    if (kind == presets::PresetKind::Configure) {
        return ConfigureWithPreset{.name = std::string(name)};
    }
    return RunPreset{.command = presets::preset_run_command(kind, name, state.source, state.cmake_command)};
}

PresetsState after_use(PresetsState state, const PresetUse& use) {
    state.running = state.running || std::holds_alternative<RunPreset>(use);
    return state;
}

PresetsState after_command(PresetsState state) {
    state.running = false;
    return state;
}

PresetsState after_load(PresetsState state, const ProjectLoad& load) {
    if (!load.succeeded) {
        return state;
    }
    state.source = load.source;
    state.read_only = load.read_only;
    state.cmake_command = load.cmake_command;
    if (load.preset) {
        state.active = *load.preset;
    } else if (load.kind == model::LoadKind::Open) {
        state.active.clear();
    }
    return state;
}

PresetsMode presets_mode(const PresetsState& state) { return {.read_only = state.read_only, .running = state.running}; }

std::optional<std::filesystem::path> cmake_command_of(const std::vector<cmake::CacheEntry>& cache) {
    const auto entry = std::ranges::find(cache, std::string_view{"CMAKE_COMMAND"}, &cmake::CacheEntry::name);
    if (entry == cache.end() || entry->value.empty()) {
        return std::nullopt;
    }
    return std::filesystem::path{entry->value};
}

QString window_title(const std::filesystem::path& source, std::string_view active) {
    if (active.empty()) {
        return window_title(source);
    }
    return QCoreApplication::translate("MainWindow", "%1 [%2] - Agentic CMake")
        .arg(QString::fromStdString(source.filename().string()), QString::fromUtf8(active.data(), active.size()));
}

std::unique_ptr<loader::ProjectSource> preset_project_source(const std::filesystem::path& source,
                                                             std::vector<loader::SourcedPreset> configure_presets,
                                                             std::string preset, loader::ConfigureRunner run,
                                                             loader::PresetHost host) {
    auto load = [source, configure_presets = std::move(configure_presets), preset = std::move(preset),
                 run = std::move(run), host = std::move(host)] {
        return loader::load_project(source, configure_presets, preset, run, host);
    };
    return std::make_unique<loader::CMakeProjectSource>(source, std::move(load));
}

}  // namespace agentic_cmake::gui
