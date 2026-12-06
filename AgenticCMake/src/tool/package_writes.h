#pragma once

#include <expected>
#include <string>

#include "tool/fwd_decls.h"

namespace agentic_cmake::tool {

// Writes the `find_package` and the vcpkg.json port of each package linked for the first time by the pending
// edits, and removes those of each package (`<name>::...`) no longer linked; gives the error message when the
// vcpkg.json cannot be changed.
std::expected<void, std::string> write_packages(const Project& loaded, const PendingProject& pending,
                                                ProjectWorkspace& workspace);

}  // namespace agentic_cmake::tool
