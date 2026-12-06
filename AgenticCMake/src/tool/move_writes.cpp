#include "tool/move_writes.h"

#include <algorithm>
#include <fstream>
#include <optional>
#include <ranges>
#include <sstream>
#include <system_error>

#include <QCoreApplication>
#include <QString>

#include "cmake/command_parser.h"
#include "cmake/target_rewrite.h"
#include "model/pending_project.h"
#include "model/project.h"
#include "tool/moved_paths.h"
#include "tool/project_workspace.h"

namespace agentic_cmake::tool {

namespace {

namespace fs = std::filesystem;

constexpr std::string_view ListsFile = "CMakeLists.txt";

std::string lists_file(std::string_view folder) {
    return (fs::path{folder} / ListsFile).lexically_normal().generic_string();
}

std::string folder_name(std::string_view folder) { return fs::path{folder}.filename().generic_string(); }

// Removes the `add_subdirectory(<name>)` call of the text before of `file`.
void remove_subdirectory(WorkingFile& file, std::string_view name) {
    for (const auto& call : cmake::parse_commands(file.old_text().value_or(""))) {
        if (call.name == "add_subdirectory" && !call.arguments.empty() && call.arguments.front().value == name) {
            file.remove_call(call.line);
        }
    }
}

std::optional<std::string> pending_parent(const PendingProject& pending, std::string_view folder) {
    const auto& directories = pending.project.directories();
    const auto found = std::ranges::find(directories, folder, &Directory::source_path);
    if (found == directories.end() || !found->parent) {
        return std::nullopt;
    }
    return directories.at(*found->parent).source_path;
}

std::string cannot_move(const std::string& from, const std::string& to) {
    return QCoreApplication::translate("ApplyCommand", "Cannot move %1 to %2")
        .arg(QString::fromStdString(from), QString::fromStdString(to))
        .toStdString();
}

// Removes `directory` and its parents left empty, up to the source `folder`, which is kept.
void remove_empty_folders(const fs::path& folder, fs::path directory) {
    std::error_code error;
    while (directory != folder && !directory.lexically_relative(folder).generic_string().starts_with("..") &&
           fs::is_empty(directory, error)) {
        fs::remove(directory, error);
        directory = directory.parent_path();
    }
}

// Moves `from` to `to` (relative to `folder`), creating the folders of `to` and removing those left empty.
bool move_on_disk(const fs::path& folder, const std::string& from, const std::string& to) {
    const auto source = folder / from;
    const auto destination = folder / to;
    std::error_code error;
    if (!fs::exists(source, error) || fs::exists(destination, error)) {
        return false;
    }
    fs::create_directories(destination.parent_path(), error);
    fs::rename(source, destination, error);
    if (error) {
        return false;
    }
    remove_empty_folders(folder, source.parent_path());
    return true;
}

std::string text_of_file(const fs::path& file) {
    std::ifstream stream{file, std::ios::binary};
    std::ostringstream text;
    text << stream.rdbuf();
    return text.str();
}

std::vector<DeletedFolder> delete_folders(const fs::path& folder, const std::vector<std::string>& removed) {
    std::vector<DeletedFolder> deleted;
    for (const auto& path : removed) {
        const auto file = folder / path / ListsFile;
        std::error_code error;
        if (!fs::is_regular_file(file, error)) {
            continue;
        }
        deleted.push_back({.path = path, .cmake_lists = text_of_file(file)});
        fs::remove(file, error);
        remove_empty_folders(folder, folder / path);
    }
    return deleted;
}

}  // namespace

void write_subdirectory_moves(const Project& loaded, const PendingProject& pending, ProjectWorkspace& workspace) {
    const auto& moves = pending.disk_moves;
    const auto removed = removed_folders(loaded, pending);
    const auto& directories = loaded.directories();
    for (const auto& directory : directories) {
        if (!directory.parent || directory.external) {
            continue;
        }
        const auto path = moved_path(directory.source_path, moves);
        const auto old_parent = moved_path(directories.at(*directory.parent).source_path, moves);
        const auto new_parent = pending_parent(pending, path);
        const auto renamed = folder_name(path) != folder_name(directory.source_path);
        if (new_parent == old_parent && !renamed) {
            continue;
        }
        if (!std::ranges::contains(removed, old_parent)) {
            remove_subdirectory(workspace.file(lists_file(old_parent)), folder_name(directory.source_path));
        }
        if (new_parent) {
            auto& file = workspace.file(lists_file(*new_parent));
            file.set_text(cmake::append_subdirectory(file.text(), folder_name(path)));
        }
    }
}

std::expected<std::vector<DeletedFolder>, std::string> write_moves(const fs::path& folder, const MovePlan& plan) {
    const auto steps = move_steps(plan.moves);
    for (auto step = steps.begin(); step != steps.end(); ++step) {
        if (!move_on_disk(folder, step->first, step->second)) {
            for (const auto& [from, to] : std::ranges::subrange{steps.begin(), step} | std::views::reverse) {
                (void)move_on_disk(folder, to, from);
            }
            return std::unexpected{cannot_move(step->first, step->second)};
        }
    }
    return delete_folders(folder, plan.removed_folders);
}

std::expected<void, std::string> undo_moves(const fs::path& folder, const MovePlan& plan,
                                            const std::vector<DeletedFolder>& deleted) {
    for (const auto& [path, cmake_lists] : deleted | std::views::reverse) {
        std::error_code error;
        fs::create_directories(folder / path, error);
        std::ofstream{folder / path / ListsFile, std::ios::binary} << cmake_lists;
    }
    std::expected<void, std::string> result;
    for (const auto& [from, to] : move_steps(plan.moves) | std::views::reverse) {
        if (!move_on_disk(folder, to, from) && result) {
            result = std::unexpected{cannot_move(to, from)};
        }
    }
    return result;
}

}  // namespace agentic_cmake::tool
