#pragma once

#include <vector>

#include "ai/fwd_decls.h"

// The tools the model calls on CMakePresets.json.

namespace agentic_cmake::ai {

// add_preset, rename_preset, remove_preset, set_preset_field, set_preset_cache_variable and
// remove_preset_cache_variable: each one calls the tool of the same name of ProjectTools and gives "OK", or the
// refusal of ProjectTools.
std::vector<AiTool> preset_ai_tools();

}  // namespace agentic_cmake::ai
