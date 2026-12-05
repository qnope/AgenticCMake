#pragma once

#include <filesystem>
#include <vector>

#include "loader/fwd_decls.h"

namespace agentic_cmake::loader {

// Marks external the directories whose source path, relative to `source` or absolute,
// is outside `source` or inside `build`.
std::vector<model::Directory> mark_external_directories(std::vector<model::Directory> directories,
                                                        const std::filesystem::path& source,
                                                        const std::filesystem::path& build);

// Keeps only the external dependencies that a project target links directly: marks external the targets of
// external directories, drops the dependencies of external targets, keeps the first external target of each
// name (an imported target is listed once per directory that imports it), adds one external Utility target per
// dependency that names no target (a library linked by name or path), and removes the external targets
// that no project target links.
std::vector<model::Target> resolve_external_targets(std::vector<model::Target> targets,
                                                    const std::vector<model::Directory>& directories);

}  // namespace agentic_cmake::loader
