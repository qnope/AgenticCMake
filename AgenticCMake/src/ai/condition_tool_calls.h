#pragma once

#include <vector>

#include "ai/fwd_decls.h"

// The AI tools that put a value of a target, or an add_subdirectory call, under a condition: set_condition and
// set_directory_condition.

namespace agentic_cmake::ai {

// The 2 condition tools; each calls the method of ProjectTools of the same name and gives `OK` when the edit is
// done, the refusal message of ProjectTools otherwise.
std::vector<AiTool> condition_ai_tools();

}  // namespace agentic_cmake::ai
