#include "tool/moved_paths.h"

#include <algorithm>
#include <functional>
#include <optional>
#include <ranges>
#include <span>

#include "model/pending_project.h"
#include "model/project.h"

namespace agentic_cmake::tool {

namespace {

using model::MoveKind;

bool is_folder_move(const DiskMove& move) { return move.kind == MoveKind::Folder; }

// True when `path` is `folder` or a path inside it.
bool is_in(std::string_view path, std::string_view folder) {
    return path.starts_with(folder) && (path.size() == folder.size() || path[folder.size()] == '/');
}

// `path` with its leading `prefix` replaced by `replacement`.
std::string replaced(std::string_view path, std::string_view prefix, std::string_view replacement) {
    return std::string{replacement}.append(path.substr(prefix.size()));
}

// `path` moved by the folder move of `moves` whose `start` folder holds it most closely, from its `start` to its
// `end` path; `path` itself when none holds it.
template <class Start, class End>
std::string by_closest_folder(std::string_view path, std::span<const DiskMove> moves, Start start, End end) {
    std::optional<DiskMove> closest;
    for (const auto& move : moves | std::views::filter(is_folder_move)) {
        if (is_in(path, start(move)) && (!closest || start(move).size() > start(*closest).size())) {
            closest = move;
        }
    }
    return closest ? replaced(path, start(*closest), end(*closest)) : std::string{path};
}

std::string_view from_of(const DiskMove& move) { return move.from; }
std::string_view to_of(const DiskMove& move) { return move.to; }

std::string moved_by_folders(std::string_view path, std::span<const DiskMove> moves) {
    return by_closest_folder(path, moves, from_of, to_of);
}

}  // namespace

std::string moved_path(std::string_view path, const std::vector<DiskMove>& moves) {
    const auto file = std::ranges::find_if(
        moves, [&](const DiskMove& move) { return move.kind == MoveKind::File && move.from == path; });
    return file != moves.end() ? file->to : moved_by_folders(path, moves);
}

std::string original_path(std::string_view path, const std::vector<DiskMove>& moves) {
    const auto file = std::ranges::find_if(
        moves, [&](const DiskMove& move) { return move.kind == MoveKind::File && move.to == path; });
    return file != moves.end() ? file->from : by_closest_folder(path, moves, to_of, from_of);
}

std::vector<std::string> removed_folders(const Project& loaded, const PendingProject& pending) {
    const auto& kept = pending.project.directories();
    std::vector<std::string> removed;
    for (const auto& directory : loaded.directories()) {
        auto path = moved_path(directory.source_path, pending.disk_moves);
        if (directory.parent && !directory.external && !std::ranges::contains(kept, path, &Directory::source_path)) {
            removed.push_back(std::move(path));
        }
    }
    std::ranges::sort(removed, std::ranges::greater{}, [](const std::string& path) { return path.size(); });
    return removed;
}

std::vector<MoveStep> move_steps(const std::vector<DiskMove>& moves) {
    std::vector<DiskMove> folders;
    std::ranges::copy_if(moves, std::back_inserter(folders), is_folder_move);
    std::vector<MoveStep> steps;
    for (std::size_t index = 0; index < folders.size(); ++index) {
        const std::span before{folders.data(), index};
        steps.emplace_back(moved_by_folders(folders[index].from, before), folders[index].to);
    }
    for (const auto& move : moves | std::views::filter(std::not_fn(is_folder_move))) {
        steps.emplace_back(moved_by_folders(move.from, folders), move.to);
    }
    return steps;
}

}  // namespace agentic_cmake::tool
