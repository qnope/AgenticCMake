#include "tool/move_folder_edit.h"

#include <QCoreApplication>

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "cmake/call_lines.h"
#include "model/disk_moves.h"
#include "model/pending_project.h"
#include "model/project.h"
#include "tool/relocated_path.h"

namespace agentic_cmake::tool {

namespace {

using Check = std::expected<void, std::string>;

// Every message is translated in the context "MoveFolderEdit"; its literals are marked with QT_TRANSLATE_NOOP.
constexpr auto Context = "MoveFolderEdit";

// A refusal whose message has a %1, replaced by `argument`.
std::unexpected<std::string> refused(const char* text, std::string_view argument) {
    const auto name = QString::fromUtf8(argument.data(), static_cast<qsizetype>(argument.size()));
    return std::unexpected{QCoreApplication::translate(Context, text).arg(name).toStdString()};
}

// The path of a project folder as relocated_path takes it: "" for the top-level folder.
std::string root_relative(std::string_view path) { return path == "." ? std::string{} : std::string{path}; }

std::string child_path(std::string_view parent, std::string_view name) {
    const auto folder = root_relative(parent);
    return folder.empty() ? std::string{name} : folder + "/" + std::string{name};
}

std::string base_name(std::string_view path) { return std::string{path.substr(path.rfind('/') + 1)}; }

bool is_under(std::string_view path, std::string_view folder) {
    return path == folder || (path.starts_with(folder) && path.size() > folder.size() && path[folder.size()] == '/');
}

std::string moved_path(const std::string& path, const PathMove& move) {
    return is_under(path, move.from) ? move.to + path.substr(move.from.size()) : path;
}

bool is_written_with_variable(std::string_view value) {
    return value.contains("${") || value.contains("$<") || value.contains('@');
}

std::optional<std::size_t> folder_index(const Project& project, std::string_view path) {
    const auto& directories = project.directories();
    const auto found = std::ranges::find_if(directories, [&](const Directory& directory) {
        return root_relative(directory.source_path) == root_relative(path);
    });
    return found == directories.end() ? std::nullopt
                                      : std::optional{static_cast<std::size_t>(found - directories.begin())};
}

// The `add_subdirectory(<name>)` call of `text`, outside any block, that names the folder `name` as written.
std::optional<cmake::LocatedCall> direct_add_subdirectory(std::string_view text, std::string_view name) {
    for (auto& located : cmake::located_calls(text)) {
        const auto& arguments = located.call.arguments;
        if (located.call.name == "add_subdirectory" && located.unconditional && arguments.size() == 1 &&
            !is_written_with_variable(arguments.front().value) && arguments.front().value == name) {
            return std::move(located);
        }
    }
    return std::nullopt;
}

// The path relative to the source folder of the path value of a target of `folder`; none for a value written
// with a variable or an absolute path.
std::optional<std::string> project_path(std::string_view folder, std::string_view value) {
    if (is_written_with_variable(value) || std::filesystem::path{value}.has_root_path()) {
        return std::nullopt;
    }
    auto path = (std::filesystem::path{root_relative(folder)} / value).lexically_normal().generic_string();
    return path.ends_with('/') ? path.substr(0, path.size() - 1) : path;
}

bool is_used_by_the_project(const PendingProject& pending, const std::string& place) {
    const auto& project = pending.project;
    if (folder_index(project, place) || std::ranges::contains(pending.sources_to_create, place) ||
        std::ranges::contains(pending.disk_moves, place, &model::DiskMove::to)) {
        return true;
    }
    return std::ranges::any_of(project.targets(), [&](const Target& target) {
        const auto& folder = project.directories().at(target.directory).source_path;
        return std::ranges::any_of(target.declared.sources, [&](const SettingValue& source) {
            return project_path(folder, source.value) == place;
        });
    });
}

Check check_free_place(const PendingProject& pending, const std::string& new_parent, const std::string& name,
                       const FolderReader& read_folder) {
    const auto place = child_path(new_parent, name);
    if (std::ranges::contains(read_folder(new_parent).entries, name) || is_used_by_the_project(pending, place)) {
        return refused(QT_TRANSLATE_NOOP("MoveFolderEdit", "%1 already exists"), place);
    }
    return {};
}

Check check_movable(const Directory& directory, const Directory& parent, const FolderReader& read_folder) {
    if (directory.external) {
        return refused(QT_TRANSLATE_NOOP("MoveFolderEdit", "The folder %1 is not part of the project"),
                       directory.source_path);
    }
    if (!direct_add_subdirectory(read_folder(parent.source_path).cmake_lists, base_name(directory.source_path))) {
        return refused(QT_TRANSLATE_NOOP("MoveFolderEdit",
                                         "The folder %1 is not added by a plain add_subdirectory call of its parent"),
                       directory.source_path);
    }
    return {};
}

// The directories with the folder at `index` (and its subfolders) moved under the folder at `new_parent`.
std::vector<Directory> moved_directories(std::vector<Directory> directories, std::size_t index,
                                         std::size_t new_parent, const PathMove& move) {
    for (auto& directory : directories) {
        directory.source_path = moved_path(directory.source_path, move);
    }
    std::erase(directories.at(*directories.at(index).parent).subdirectories, index);
    directories.at(index).parent = new_parent;
    directories.at(new_parent).subdirectories.push_back(index);
    return directories;
}

bool relocate(std::vector<SettingValue>& values, const Relocation& relocation) {
    auto changed = false;
    for (auto& value : values) {
        if (value.call.lock == CallLock::None) {
            auto relocated = relocated_path(value.value, relocation);
            changed = changed || relocated != value.value;
            value.value = std::move(relocated);
        }
    }
    return changed;
}

// The pending project whose project has `directories`, its targets with their path values relocated by `move`.
PendingProject with_moved_folder(const PendingProject& pending, std::vector<Directory> directories,
                                 const PathMove& move) {
    auto result = pending;
    auto targets = pending.project.targets();
    for (auto& target : targets) {
        const auto& old_folder = pending.project.directories().at(target.directory).source_path;
        const Relocation relocation{.old_folder = root_relative(old_folder),
                                    .new_folder = root_relative(directories.at(target.directory).source_path),
                                    .folder_moves = {move}};
        const auto sources = relocate(target.declared.sources, relocation);
        const auto includes = relocate(target.declared.include_directories, relocation);
        const auto resources = relocate(target.declared.resources, relocation);
        if (sources || includes || resources || is_under(old_folder, move.from)) {
            result.changed_targets.insert(target.name);
        }
    }
    for (auto& source : result.sources_to_create) {
        source = moved_path(source, move);
    }
    result.project = Project{std::move(directories), std::move(targets), pending.project.aliases(),
                             pending.project.name(), pending.project.qt_auto()};
    result.disk_moves = model::with_disk_move(
        pending.disk_moves, model::DiskMove{.kind = model::MoveKind::Folder, .from = move.from, .to = move.to});
    return result;
}

// Reads the folders as the move leaves them: the old parent no longer holds the folder `name` on disk, nor its
// `add_subdirectory` call.
FolderReader reading_after_move(const FolderReader& read_folder, const std::string& old_parent,
                                const std::string& name) {
    auto content = read_folder(old_parent);
    std::erase(content.entries, name);
    if (const auto call = direct_add_subdirectory(content.cmake_lists, name)) {
        cmake::Lines lines{content.cmake_lists};
        lines.replace(call->call.line, call->last_line, std::nullopt);
        content.cmake_lists = lines.text();
    }
    return [read_folder, old_parent, content = std::move(content)](const std::string& folder) {
        return folder == old_parent ? content : read_folder(folder);
    };
}

}  // namespace

EditResult move_folder(const PendingProject& pending, std::string_view folder, std::string_view new_parent,
                       const FolderReader& read_folder) {
    const auto& directories = pending.project.directories();
    const auto index = folder_index(pending.project, folder);
    if (!index || !directories.at(*index).parent) {
        return refused(QT_TRANSLATE_NOOP("MoveFolderEdit", "The folder %1 cannot be moved"), folder);
    }
    const auto parent_index = folder_index(pending.project, new_parent);
    if (!parent_index || directories.at(*parent_index).external) {
        return refused(QT_TRANSLATE_NOOP("MoveFolderEdit", "%1 is not a folder of the project"), new_parent);
    }
    const auto& directory = directories.at(*index);
    const auto& old_parent = directories.at(*directory.parent);
    const auto& target_parent = directories.at(*parent_index);
    if (is_under(root_relative(target_parent.source_path), directory.source_path) ||
        *parent_index == *directory.parent) {
        return pending;
    }
    const auto name = base_name(directory.source_path);
    if (auto check = check_movable(directory, old_parent, read_folder); !check) {
        return std::unexpected{std::move(check.error())};
    }
    if (auto check = check_free_place(pending, target_parent.source_path, name, read_folder); !check) {
        return std::unexpected{std::move(check.error())};
    }
    const PathMove move{.from = directory.source_path, .to = child_path(target_parent.source_path, name)};
    const auto old_parent_path = old_parent.source_path;
    auto moved = with_moved_folder(pending, moved_directories(directories, *index, *parent_index, move), move);
    return without_empty_folder(moved, old_parent_path, reading_after_move(read_folder, old_parent_path, name));
}

}  // namespace agentic_cmake::tool
