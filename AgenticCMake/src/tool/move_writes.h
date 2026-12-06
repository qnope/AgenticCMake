#pragma once

#include <expected>
#include <filesystem>
#include <string>
#include <vector>

#include "model/disk_moves.h"
#include "tool/fwd_decls.h"

namespace agentic_cmake::tool {

// Each folder of the `loaded` project whose parent changed: its `add_subdirectory` removed from the file of its
// old parent (unless that folder is removed too) and appended to the file of its new parent; each removed folder:
// its `add_subdirectory` removed from its parent. The files are taken at their paths once the moves are applied.
void write_subdirectory_moves(const Project& loaded, const PendingProject& pending, ProjectWorkspace& workspace);

// What Apply moves and deletes on disk: the pending disk moves, and the folders (paths once the moves are
// applied) that the pending project no longer has.
struct MovePlan {
    std::vector<model::DiskMove> moves{};
    std::vector<std::string> removed_folders{};
};

// A folder deleted by Apply: its path relative to the source folder, and the text of its CMakeLists.txt.
struct DeletedFolder {
    std::string path{};
    std::string cmake_lists{};
};

// Moves the files and folders of `plan` on disk, under `folder`, then deletes each removed folder (its
// CMakeLists.txt, then the folder when nothing else is left in it); gives the deleted folders. A move whose
// source does not exist or whose destination exists is refused: the moves done before it are undone, nothing is
// deleted, and the error names it.
std::expected<std::vector<DeletedFolder>, std::string> write_moves(const std::filesystem::path& folder,
                                                                    const MovePlan& plan);

// Undoes write_moves: the deleted folders written back, then the moves done backwards; gives the first move that
// cannot be undone.
std::expected<void, std::string> undo_moves(const std::filesystem::path& folder, const MovePlan& plan,
                                            const std::vector<DeletedFolder>& deleted);

}  // namespace agentic_cmake::tool
