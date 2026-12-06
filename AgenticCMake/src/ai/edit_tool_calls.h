#pragma once

#include <vector>

#include "ai/fwd_decls.h"

// The tools of the model on the edits and on the cache variables of the project.

namespace agentic_cmake::ai {

// The tools apply, cancel, undo, redo, configure_variables, discard_variables and cancel_variables, with no
// argument, and set_variable(name, value): each one calls the method of ProjectTools of the same name and gives
// "OK", or the message of its refusal.
std::vector<AiTool> edit_ai_tools();

}  // namespace agentic_cmake::ai
