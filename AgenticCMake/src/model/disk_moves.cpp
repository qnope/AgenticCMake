#include "model/disk_moves.h"

#include <algorithm>
#include <cstddef>
#include <limits>
#include <optional>
#include <string_view>

namespace agentic_cmake::model {

namespace {

using PathOfMove = std::string DiskMove::*;

constexpr std::size_t NoSkippedMove = std::numeric_limits<std::size_t>::max();

// `path` with its start `old_start` replaced by `new_start`, or none when `path` is not `old_start` and, for a folder
// move, not inside it.
std::optional<std::string> rebased(const std::string& path, MoveKind kind, const std::string& old_start,
                                   const std::string& new_start) {
    if (path == old_start) {
        return new_start;
    }
    if (kind == MoveKind::Folder && path.starts_with(old_start + '/')) {
        return new_start + std::string_view{path}.substr(old_start.size());
    }
    return std::nullopt;
}

// `path` rebased from the `old_end` to the `new_end` of the move of `moves` (other than `skipped`) whose `old_end`
// holds `path` the most closely, or `path` when no move holds it.
std::string rebased_by_closest_move(const std::string& path, const std::vector<DiskMove>& moves, PathOfMove old_end,
                                    PathOfMove new_end, std::size_t skipped = NoSkippedMove) {
    std::string result = path;
    std::size_t closest_size = 0;
    for (std::size_t index = 0; index < moves.size(); ++index) {
        const DiskMove& move = moves[index];
        const auto new_path = rebased(path, move.kind, move.*old_end, move.*new_end);
        if (index != skipped && new_path && (move.*old_end).size() > closest_size) {
            result = *new_path;
            closest_size = (move.*old_end).size();
        }
    }
    return result;
}

// `moves` without the moves that leave their file or folder where the other moves put it.
std::vector<DiskMove> without_no_op_moves(const std::vector<DiskMove>& moves) {
    std::vector<DiskMove> kept;
    for (std::size_t index = 0; index < moves.size(); ++index) {
        const DiskMove& move = moves[index];
        if (rebased_by_closest_move(move.from, moves, &DiskMove::from, &DiskMove::to, index) != move.to) {
            kept.push_back(move);
        }
    }
    return kept;
}

}  // namespace

std::vector<DiskMove> with_disk_move(std::vector<DiskMove> pending, const DiskMove& move) {
    const DiskMove added{.kind = move.kind,
                         .from = rebased_by_closest_move(move.from, pending, &DiskMove::to, &DiskMove::from),
                         .to = move.to};
    bool chained = false;
    std::size_t position = pending.size();
    for (std::size_t index = 0; index < pending.size(); ++index) {
        DiskMove& pending_move = pending[index];
        if (const auto new_place = rebased(pending_move.to, move.kind, move.from, move.to)) {
            chained = chained || pending_move.to == move.from;
            if (pending_move.kind == MoveKind::Folder && pending_move.to != move.from) {
                position = std::min(position, index);
            }
            pending_move.to = *new_place;
        }
    }
    if (!chained) {
        pending.insert(pending.begin() + static_cast<std::ptrdiff_t>(position), added);
    }
    return without_no_op_moves(pending);
}

}  // namespace agentic_cmake::model
