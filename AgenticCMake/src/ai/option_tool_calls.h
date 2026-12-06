#pragma once

#include <vector>

#include "ai/fwd_decls.h"

// The AI tools on the declared option() calls of the project: create_option, edit_option and delete_option.

namespace agentic_cmake::ai {

// The 3 option tools; each calls the method of ProjectTools of the same name and gives `OK` when the edit is done,
// the refusal message of ProjectTools otherwise.
std::vector<AiTool> option_ai_tools();

}  // namespace agentic_cmake::ai
