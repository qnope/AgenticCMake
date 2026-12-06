#include "tool/pending_folder_reader.h"

#include <algorithm>
#include <ranges>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "cmake/call_extent.h"
#include "model/disk_moves.h"
#include "model/pending_project.h"
#include "model/project.h"
#include "tool/project_paths.h"

namespace agentic_cmake::tool {

namespace {

// The path of the entry `name` of the folder at `source_path`.
std::string entry_path(std::string_view source_path, std::string_view name) {
    return child_path(folder_key(source_path), name);
}

bool is_moved(std::string_view path, const PendingProject& pending) {
    return std::ranges::contains(pending.disk_moves, path, &model::DiskMove::from);
}

bool holds_moved(std::string_view path, const PendingProject& pending) {
    const auto prefix = std::string{path} + "/";
    return std::ranges::any_of(pending.disk_moves,
                               [&](const model::DiskMove& move) { return move.from.starts_with(prefix); });
}

// True when the entry at `path` is left after the disk moves: it is not moved, and it is not a folder whose
// entries all move away.
bool is_left(const std::string& path, const PendingProject& pending, const FolderReader& read_folder) {
    if (is_moved(path, pending)) {
        return false;
    }
    if (!holds_moved(path, pending)) {
        return true;
    }
    return std::ranges::any_of(read_folder(path).entries, [&](const std::string& entry) {
        return is_left(entry_path(path, entry), pending, read_folder);
    });
}

// The entries of `folder` that the disk moves bring in: the first name, under the folder, of each place they move to.
std::vector<std::string> moved_in_entries(const std::string& folder, const PendingProject& pending) {
    std::vector<std::string> entries;
    for (const auto& move : pending.disk_moves) {
        const auto rest = path_under(move.to, folder_key(folder));
        if (rest && !rest->empty()) {
            entries.push_back(rest->substr(0, rest->find('/')));
        }
    }
    return entries;
}

// The first lines of the calls of `target` in its definition file.
std::set<int> call_lines(const Target& target) {
    std::set<int> lines{target.definition_line};
    const auto& settings = target.declared;
    for (const auto* values : {&settings.sources, &settings.include_directories, &settings.compile_definitions,
                               &settings.compile_options, &settings.compile_features, &settings.links,
                               &settings.aliases, &settings.resources}) {
        for (const auto& value : *values) {
            if (value.call.file == target.definition_file && value.call.line > 0) {
                lines.insert(value.call.line);
            }
        }
    }
    return lines;
}

// The path on disk of `folder`, a path once the pending moves are applied: under the `from` of the closest folder
// move that ends at it or around it, or the folder itself when no folder move puts it in place.
std::string disk_path(const std::string& folder, const PendingProject& pending) {
    const auto key = folder_key(folder);
    const model::DiskMove* closest = nullptr;
    for (const auto& move : pending.disk_moves) {
        if (move.kind == model::MoveKind::Folder && path_under(key, move.to) &&
            (!closest || move.to.size() > closest->to.size())) {
            closest = &move;
        }
    }
    if (!closest) {
        return folder;
    }
    const auto rest = *path_under(key, closest->to);
    return rest.empty() ? closest->from : child_path(closest->from, rest);
}

// The lines of the calls, in `text` (the CMakeLists.txt of `folder`, read on disk in `on_disk`), of the targets
// defined in that file that the pending project has in another folder.
std::set<int> moved_out_lines(const PendingProject& pending, const std::string& folder, const std::string& on_disk,
                              std::string_view text) {
    const auto file = entry_path(on_disk, "CMakeLists.txt");
    std::set<int> lines;
    for (const auto& target : pending.project.targets()) {
        const auto& directory = pending.project.directories()[target.directory];
        if (target.external || target.definition_line <= 0 || target.definition_file != file ||
            directory.source_path == folder) {
            continue;
        }
        for (const auto first : call_lines(target)) {
            const auto last = cmake::call_last_line(text, first).value_or(first);
            for (auto line = first; line <= last; ++line) {
                lines.insert(line);
            }
        }
    }
    return lines;
}

// `text` with the lines `removed` (1-based) left blank.
std::string without_lines(std::string_view text, const std::set<int>& removed) {
    std::string result;
    int number = 1;
    for (const auto line : std::views::split(text, '\n')) {
        if (number > 1) {
            result += '\n';
        }
        if (!removed.contains(number)) {
            result += std::string_view{line};
        }
        ++number;
    }
    return result;
}

}  // namespace

FolderReader pending_folder_reader(const PendingProject& pending, FolderReader read_folder) {
    return [pending, read_folder = std::move(read_folder)](const std::string& folder) {
        const auto on_disk = disk_path(folder, pending);
        auto content = read_folder(on_disk);
        std::erase_if(content.entries, [&](const std::string& entry) {
            return !is_left(entry_path(on_disk, entry), pending, read_folder);
        });
        for (auto& entry : moved_in_entries(folder, pending)) {
            if (!std::ranges::contains(content.entries, entry)) {
                content.entries.push_back(std::move(entry));
            }
        }
        content.cmake_lists = without_lines(content.cmake_lists,
                                            moved_out_lines(pending, folder, on_disk, content.cmake_lists));
        return content;
    };
}

}  // namespace agentic_cmake::tool
