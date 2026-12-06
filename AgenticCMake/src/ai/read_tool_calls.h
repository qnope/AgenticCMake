#pragma once

#include <vector>

#include "ai/fwd_decls.h"

// The AI tools that read the state of the app: read_state, read_project, read_target, read_variables,
// read_presets and read_preset. They change nothing.

namespace agentic_cmake::ai {

// The 6 read tools; each gives the JSON text of the read method of ProjectTools of the same name, or its refusal
// message (every one but read_state is refused when no project is loaded).
std::vector<AiTool> read_ai_tools();

}  // namespace agentic_cmake::ai
