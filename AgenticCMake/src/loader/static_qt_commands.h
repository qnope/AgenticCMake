#pragma once

#include <string_view>

#include "cmake/command_parser.h"
#include "loader/static_commands.h"
#include "loader/static_variables.h"

namespace agentic_cmake::loader {

// Whether the static reader runs `command` with run_qt_command: qt_add_executable, qt_add_library,
// qt_add_resources and qt_wrap_ui, with their qt6_ names, and qt5_add_resources and qt5_wrap_ui.
bool is_qt_command(std::string_view command);

// Runs a call of is_qt_command:
// - qt_add_executable and qt_add_library add the target that add_executable and add_library add, without
//   MANUAL_FINALIZATION among its sources;
// - qt_add_resources(<target> <name> ... FILES files...) (a call with FILES, or on a defined target)
//   declares the files as resources of the target, with the call and its lock, and adds nothing when the
//   target is not defined;
// - qt_add_resources(<VAR> files... [OPTIONS ...]) and qt_wrap_ui(<VAR> files... [OPTIONS ...]) append the
//   listed files to the variable, which becomes unknown when one of them is.
void run_qt_command(const cmake::CommandCall& call, Scope& scope, ReadState& state);

}  // namespace agentic_cmake::loader
