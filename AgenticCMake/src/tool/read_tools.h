#pragma once

#include <expected>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "cmake/cmake_cache.h"
#include "model/pending_project.h"
#include "model/project.h"
#include "presets/presets_file.h"
#include "tool/fwd_decls.h"

// The read tools: the state of the app that an AI reads, as values. They change nothing.
namespace agentic_cmake::tool {

// A cache entry with its pending value when it has one; `pending` tells whether it has one.
struct VariableEntry {
    cmake::CacheEntry entry{};
    bool pending = false;
};

// The names of the presets of each kind, every kind present: those of CMakePresets.json, then those of
// CMakeUserPresets.json, each in the order of its file.
using PresetNames = std::map<presets::PresetKind, std::vector<std::string>>;

// The state of the app: whether a project is loaded, whether it is read-only, its source folder, whether target
// edits or variable values are pending, and the texts of the next undo and redo (empty when there is none).
struct ToolsState {
    bool loaded = false;
    bool read_only = false;
    std::filesystem::path source_folder{};
    bool target_edits_pending = false;
    bool variable_values_pending = false;
    std::string undo_text{};
    std::string redo_text{};

    friend bool operator==(const ToolsState&, const ToolsState&) = default;
};

// The pending project of the session: its targets, directories, changed targets and sources to create.
[[nodiscard]] PendingProject read_project(const EditSession& session);

// The target of the pending project named `name`, with its declared settings and its effective ones when cmake
// ran; refused with "Unknown target <name>".
[[nodiscard]] std::expected<Target, std::string> read_target(const PendingProject& pending, std::string_view name);

// Every loaded entry, in the order of the cache, with its pending value and flag when it has one.
[[nodiscard]] std::vector<VariableEntry> read_variables(const VariableEditing& variables);

// The preset names of CMakePresets.json (`project`) and CMakeUserPresets.json (`user`); a missing file has none.
// A file that cannot be read or parsed is refused with the message, after the name of the file.
[[nodiscard]] std::expected<PresetNames, std::string> read_preset_names(const PresetsStorage& project,
                                                                        const PresetsStorage& user);

// The JSON object of the preset `name` of `kind`, as its file writes it (nothing inherited); searched in
// CMakePresets.json, then in CMakeUserPresets.json. Refused with "Unknown preset <name>".
[[nodiscard]] std::expected<presets::Json, std::string> read_preset(const PresetsStorage& project,
                                                                    const PresetsStorage& user,
                                                                    presets::PresetKind kind, std::string_view name);

// The state of the app; `source_folder` is nullopt when no project is loaded, and `session` is null when no
// project is loaded or when it is read-only.
[[nodiscard]] ToolsState read_state(const std::optional<std::filesystem::path>& source_folder, bool read_only,
                                    const EditSession* session, const CommandStack& stack,
                                    const VariableEditing& variables);

}  // namespace agentic_cmake::tool
