#pragma once

#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "model/disk_moves.h"
#include "tool/fwd_decls.h"

namespace agentic_cmake::tool {

using model::DiskMove;

// A path relative to the source folder (`libs/foo/a.cpp`) once the pending `moves` are applied.
std::string moved_path(std::string_view path, const std::vector<DiskMove>& moves);

// The path before the pending `moves` of a path relative to the source folder once they are applied.
std::string original_path(std::string_view path, const std::vector<DiskMove>& moves);

// The folders of the `loaded` project (as moved by the pending disk moves) that the pending project no longer
// has, the deepest first.
std::vector<std::string> removed_folders(const Project& loaded, const PendingProject& pending);

// One move on disk, from a path to another, both relative to the source folder.
using MoveStep = std::pair<std::string, std::string>;

// The steps that apply `moves` on disk, in order: the folder moves, then the file moves. Undoing them is the
// same steps backwards, each from its second path to its first one.
std::vector<MoveStep> move_steps(const std::vector<DiskMove>& moves);

}  // namespace agentic_cmake::tool
