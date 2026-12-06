#pragma once

#include <string>
#include <vector>

namespace agentic_cmake::model {

// What a disk move moves: one file or a whole folder.
enum class MoveKind { File, Folder };

// A file or a folder that the pending edits move on disk, with paths relative to the source folder.
//
// In a list of pending moves, every `from` is the path on disk before any of the moves, and every `to` is the path
// after all of them. A folder move comes before the folder moves that end inside it.
//
// To apply the list: first the folder moves, in list order, each from its `from` as moved by the folder moves applied
// before it; then the file moves, each from its `from` as moved by all the folder moves, to its `to`.
// To undo the list: the same steps backwards, first the file moves, each from its `to` back to its `from` as moved by
// all the folder moves; then the folder moves in reverse list order, each from its `to` back to its `from` as moved
// by the folder moves before it.
struct DiskMove {
    MoveKind kind = MoveKind::File;
    std::string from{};
    std::string to{};

    friend bool operator==(const DiskMove&, const DiskMove&) = default;
};

// The pending moves after `move`, whose `from` is a path on disk once the pending moves are applied; the result keeps
// the meaning of the list above. A pending move that ends where `move` starts (or inside the folder it moves) now
// ends at the new place, so a chain of moves is one move; any other move is added with its `from` taken back to its
// path before the pending moves; a move that leaves its file or folder where the other moves put it is no move.
std::vector<DiskMove> with_disk_move(std::vector<DiskMove> pending, const DiskMove& move);

}  // namespace agentic_cmake::model
