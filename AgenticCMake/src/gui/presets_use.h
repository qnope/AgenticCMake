#pragma once

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include <QString>

#include "cmake/cmake_cache.h"
#include "cmake/configure_runner.h"
#include "gui/fwd_decls.h"
#include "gui/presets_panel.h"
#include "loader/presets_loader.h"
#include "loader/project_loader.h"
#include "loader/project_source.h"
#include "model/project_editing.h"
#include "presets/preset_run_command.h"

namespace agentic_cmake::gui {

// What "Use" of the Presets panel works with: the source folder of the project, the cmake of its cache, its
// active configure preset (empty for none), whether it is read-only and whether a preset command runs.
struct PresetsState {
    std::filesystem::path source{};
    std::optional<std::filesystem::path> cmake_command{};
    std::string active{};
    bool read_only = false;
    bool running = false;
};

// "Use" does nothing: read-only project, a command runs, or no project.
struct NoUse {};

// "Use" on a configure preset: the project is configured again with it, in the background.
struct ConfigureWithPreset {
    std::string name;
};

// "Use" on a build, test, package or workflow preset: its command runs in the background.
struct RunPreset {
    presets::PresetRunCommand command;
};

using PresetUse = std::variant<NoUse, ConfigureWithPreset, RunPreset>;

// What "Use" on the preset `name` of `kind` does.
PresetUse preset_use(const PresetsState& state, presets::PresetKind kind, std::string_view name);

// The state once "Use" has started: a preset command runs.
PresetsState after_use(PresetsState state, const PresetUse& use);

// The state once the preset command has finished.
PresetsState after_command(PresetsState state);

// A load of the project ended: how it was loaded, the configure preset it used (none for File > Open or
// "Configure"), whether it succeeded, and what was loaded.
struct ProjectLoad {
    model::LoadKind kind = model::LoadKind::Open;
    std::optional<std::string> preset{};
    bool succeeded = false;
    std::filesystem::path source{};
    bool read_only = false;
    std::optional<std::filesystem::path> cmake_command{};
};

// The state after a load: a failure changes nothing; a load with a preset makes it active, an opened project
// has none, "Configure" keeps it.
PresetsState after_load(PresetsState state, const ProjectLoad& load);

// The mode of the Presets panel.
PresetsMode presets_mode(const PresetsState& state);

// The CMAKE_COMMAND of the cache, if any.
std::optional<std::filesystem::path> cmake_command_of(const std::vector<cmake::CacheEntry>& cache);

// The window title of a project configured with the preset `active`; the plain title when it is empty.
QString window_title(const std::filesystem::path& source, std::string_view active);

// The source that configures `source` with the configure preset `preset`, then reads the project from its
// binaryDir.
std::unique_ptr<loader::ProjectSource> preset_project_source(
    const std::filesystem::path& source, std::vector<loader::SourcedPreset> configure_presets, std::string preset,
    loader::ConfigureRunner run = cmake::run_configure, loader::PresetHost host = loader::current_preset_host());

}  // namespace agentic_cmake::gui
