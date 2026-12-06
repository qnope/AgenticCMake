#pragma once

#include <string_view>

#include "cmake/command_parser.h"
#include "loader/static_commands.h"
#include "loader/static_variables.h"
#include "model/qt_auto.h"

namespace agentic_cmake::loader {

// Whether the static reader runs `command` with run_qt_auto_command: set_target_properties, set_property
// and qt_standard_project_setup (or qt6_standard_project_setup).
bool is_qt_auto_command(std::string_view command);

// Runs a call of is_qt_auto_command: qt_standard_project_setup() sets CMAKE_AUTOMOC and CMAKE_AUTOUIC ON
// (and the project switches when the top-level CMakeLists.txt calls it unconditionally);
// set_target_properties(targets... PROPERTIES AUTOMOC ON ...) and set_property(TARGET targets... PROPERTY
// AUTOMOC ON) write the AUTOMOC, AUTOUIC and AUTORCC values on the targets, with the call and its lock;
// any other property changes nothing.
void run_qt_auto_command(const cmake::CommandCall& call, Scope& scope, ReadState& state);

// The switches that a target created in `scope` inherits from CMAKE_AUTOMOC, CMAKE_AUTOUIC and CMAKE_AUTORCC.
model::TargetQtAuto inherited_qt_auto(const Scope& scope);

// After the call `call` ran in `scope`: a set() or unset() of CMAKE_AUTO* written unconditionally in the
// top-level CMakeLists.txt makes the project switch take the new value, from set().
void record_project_auto(const cmake::CommandCall& call, const Scope& scope, ReadState& state);

}  // namespace agentic_cmake::loader
