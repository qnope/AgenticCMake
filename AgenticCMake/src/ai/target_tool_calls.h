#pragma once

#include <vector>

#include "ai/fwd_decls.h"

// The 15 tools of the model on the targets: each one checks its arguments and calls the method of
// tool::ProjectTools of the same name. A done edit gives the result "OK", a refused one the refusal of ProjectTools.

namespace agentic_cmake::ai {

// create_target, delete_target, rename_target, change_target_type, add_value, remove_value, remove_values,
// change_value, change_visibility, add_source, link_package, add_namespace, link_qt_modules, set_target_auto and
// set_project_auto, in this order.
std::vector<AiTool> target_ai_tools();

}  // namespace agentic_cmake::ai
