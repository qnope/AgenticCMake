#include "tool/read_tools.h"

#include <QCoreApplication>

#include <algorithm>
#include <utility>

#include "tool/command_stack.h"
#include "tool/edit_commands.h"
#include "tool/preset_commands.h"
#include "tool/variable_editing.h"

namespace agentic_cmake::tool {

namespace {

// The messages are translated in the context "ReadTools".
std::string unknown(const char* text, std::string_view name) {
    return QCoreApplication::translate("ReadTools", text)
        .arg(QString::fromUtf8(name.data(), static_cast<qsizetype>(name.size())))
        .toStdString();
}

// The presets of one file: none when it is missing; a read or parse error starts with the name of the file.
std::expected<presets::PresetsFile, std::string> read_file(const PresetsStorage& storage, std::string_view file_name) {
    auto text = storage.read();
    if (!text) {
        return std::unexpected{std::move(text.error())};
    }
    if (!*text) {
        return presets::PresetsFile{};
    }
    auto file = presets::read_presets_file(**text);
    if (!file) {
        return std::unexpected{std::string{file_name} + ": " + file.error()};
    }
    return file;
}

// The presets of CMakePresets.json, then those of CMakeUserPresets.json.
std::expected<std::vector<presets::PresetsFile>, std::string> read_files(const PresetsStorage& project,
                                                                        const PresetsStorage& user) {
    auto project_file = read_file(project, "CMakePresets.json");
    if (!project_file) {
        return std::unexpected{std::move(project_file.error())};
    }
    auto user_file = read_file(user, "CMakeUserPresets.json");
    if (!user_file) {
        return std::unexpected{std::move(user_file.error())};
    }
    return std::vector{std::move(*project_file), std::move(*user_file)};
}

}  // namespace

PendingProject read_project(const EditSession& session) { return session.pending(); }

std::expected<Target, std::string> read_target(const PendingProject& pending, std::string_view name) {
    if (auto target = pending.project.find_target(name)) {
        return std::move(*target);
    }
    return std::unexpected{unknown(QT_TRANSLATE_NOOP("ReadTools", "Unknown target %1"), name)};
}

std::vector<VariableEntry> read_variables(const VariableEditing& variables) {
    const auto changes = variables.changes();
    std::vector<VariableEntry> result;
    for (const auto& entry : variables.entries()) {
        const bool pending = std::ranges::contains(changes, entry.name, &cmake::CacheEntry::name);
        result.push_back({.entry = entry, .pending = pending});
    }
    return result;
}

std::expected<PresetNames, std::string> read_preset_names(const PresetsStorage& project, const PresetsStorage& user) {
    const auto files = read_files(project, user);
    if (!files) {
        return std::unexpected{files.error()};
    }
    PresetNames names;
    for (const auto kind : presets::AllPresetKinds) {
        auto& kind_names = names[kind];
        for (const auto& file : *files) {
            for (const auto& preset : file.of(kind)) {
                kind_names.push_back(preset.name);
            }
        }
    }
    return names;
}

std::expected<presets::Json, std::string> read_preset(const PresetsStorage& project, const PresetsStorage& user,
                                                      presets::PresetKind kind, std::string_view name) {
    const auto files = read_files(project, user);
    if (!files) {
        return std::unexpected{files.error()};
    }
    for (const auto& file : *files) {
        const auto& kind_presets = file.of(kind);
        const auto found = std::ranges::find(kind_presets, name, &presets::Preset::name);
        if (found != kind_presets.end()) {
            return found->fields;
        }
    }
    return std::unexpected{unknown(QT_TRANSLATE_NOOP("ReadTools", "Unknown preset %1"), name)};
}

ToolsState read_state(const std::optional<std::filesystem::path>& source_folder, bool read_only,
                      const EditSession* session, const CommandStack& stack, const VariableEditing& variables) {
    return ToolsState{.loaded = source_folder.has_value(),
                      .read_only = source_folder && read_only,
                      .source_folder = source_folder.value_or(std::filesystem::path{}),
                      .target_edits_pending = session != nullptr && session->has_pending_edits(),
                      .variable_values_pending = variables.has_changes(),
                      .undo_text = stack.undo_text(),
                      .redo_text = stack.redo_text()};
}

}  // namespace agentic_cmake::tool
