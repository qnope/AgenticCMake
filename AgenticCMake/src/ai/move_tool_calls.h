#pragma once

#include <vector>

#include "ai/fwd_decls.h"

// The tools that move a target or a folder of the project, as a drop in the project tree does.

namespace agentic_cmake::ai {

// The tools move_target ({target, folder}) and move_folder ({folder, new_parent}), whose folders are directory
// paths of the project relative to its source folder (`.` for the top-level folder). Each calls the move of
// ProjectTools: `OK` when done, its refusal message otherwise. The moves stay pending until apply.
std::vector<AiTool> move_ai_tools();

}  // namespace agentic_cmake::ai
