#pragma once

#include <expected>
#include <string>
#include <string_view>
#include <vector>

#include "model/pending_project.h"
#include "model/project.h"
#include "tool/fwd_decls.h"

namespace agentic_cmake::tool {

// The package of the Qt modules: `find_package(Qt6 REQUIRED COMPONENTS <module>...)`, linked as `Qt6::<module>`.
inline constexpr std::string_view QtPackage = "Qt6";

// Links `Qt6::<module>` of each of `modules` (`Widgets`) to a target with `visibility`, in one
// `target_link_libraries` call, and records each module with `add_to_vcpkg` in the pending Qt modules. A module
// already linked to the target, with any visibility, is not linked again. Refused as add_value.
EditResult link_qt_modules(const PendingProject& pending, std::string_view target,
                           const std::vector<std::string>& modules, Visibility visibility, bool add_to_vcpkg);

// Writes the Qt modules of `pending` that differ from `loaded`: in the top-level CMakeLists.txt, the components
// of the modules recorded and linked added to `find_package(Qt6 REQUIRED COMPONENTS ...)`, and those of the
// modules that no target links any more removed; in vcpkg.json, the port and feature of each recorded module to
// add to vcpkg, and the feature of each module no longer linked removed, its port too when no module of that port
// is linked any more. Gives the message of a malformed vcpkg.json.
std::expected<void, std::string> write_qt_links(const Project& loaded, const PendingProject& pending,
                                                ProjectWorkspace& workspace);

}  // namespace agentic_cmake::tool
