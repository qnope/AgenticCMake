#pragma once

#include <string>
#include <vector>

#include "tool/fwd_decls.h"

namespace agentic_cmake::cmake {
struct TargetCallLines;
}

namespace agentic_cmake::tool {

// The calls of the unlocked values of a target (B20): its unconditional `target_*` calls in the written order,
// then the block of each of its chains in their order, the calls of each branch formatted as the unconditional
// ones; a value with a configuration term is written `$<$<CONFIG:...>:value>`; a chain with no value left gives
// no block.
std::vector<std::string> target_calls(const Target& target);

// The lines of a loaded target in its definition file: its `add_*` call, its unlocked unconditional calls and
// its recognized chains.
cmake::TargetCallLines target_call_lines(const Target& loaded);

// Rewrites the changed and deleted options of the loaded project in the file of their call (B8).
void rewrite_options(const Project& loaded, const Project& pending, ProjectWorkspace& workspace);

// Adds the new options of the pending project, not written yet, to the top-level file (B8).
void add_new_options(const Project& pending, ProjectWorkspace& workspace);

// Rewrites the `add_subdirectory` call of each directory whose condition changed in its parent file (B7).
void write_directory_conditions(const Project& loaded, const PendingProject& pending, ProjectWorkspace& workspace);

}  // namespace agentic_cmake::tool
