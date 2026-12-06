#pragma once

#include <string_view>

#include "model/pending_project.h"
#include "model/project.h"
#include "model/qt_auto.h"
#include "tool/fwd_decls.h"

namespace agentic_cmake::tool {

// Turns the switch `which` of a target ON or OFF: ON writes the value on the target; OFF removes the written
// value (the target inherits OFF), or writes OFF on a target that inherits ON. Refused for an external target,
// when the project switch is ON, or when the value is written in a locked call.
EditResult set_target_auto(const PendingProject& pending, std::string_view target, model::QtAuto which, bool on);

// Turns the switch `which` of the project ON or OFF. ON removes the value written on every target, which then
// inherits ON; refused, changing nothing, when one of these values is written in a locked call. OFF makes the
// targets that inherit it inherit OFF; refused when the switch comes from qt_standard_project_setup().
EditResult set_project_auto(const PendingProject& pending, model::QtAuto which, bool on);

// After the source `path` was added to `target`: for a form (`.ui`) or a resource (`.qrc`) whose switch AUTOUIC
// or AUTORCC is OFF on the target and on the project, the switch turned ON as by set_target_auto with the
// warning `AUTOUIC was OFF on <target>: it is now ON`; otherwise `pending` as it is.
EditResult turn_on_auto_for_source(const PendingProject& pending, std::string_view target, std::string_view path);

// Writes the switches of `pending` that differ from `loaded`: the value written on each target in its definition
// file, and `set(CMAKE_AUTO* ON)` in the top-level CMakeLists.txt.
void write_qt_auto(const Project& loaded, const PendingProject& pending, ProjectWorkspace& workspace);

}  // namespace agentic_cmake::tool
