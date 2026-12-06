#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "cmake/target_rewrite.h"

#include "tool/fwd_decls.h"

namespace agentic_cmake::tool {

// The calls of the unlocked values of a target (B20): its unconditional `target_*` calls in the written order,
// then the block of each of its chains in their order, the calls of each branch formatted as the unconditional
// ones; a value with a configuration term is written `$<$<CONFIG:...>:value>`; a chain with no value left gives
// no block.
std::vector<std::string> target_calls(const Target& target);

// The lines of a loaded target in its definition file: its `add_*` call, its unlocked unconditional calls (alias
// calls included) and its recognized chains.
cmake::TargetCallLines target_call_lines(const Target& loaded);

// The lines of a changed target in its definition file and the calls written in their place (B6, B20).
struct TargetRewrite {
    cmake::TargetCallLines lines{};
    // The calls that follow the `add_*` call, then the blocks of the chains added by an edit.
    std::vector<std::string> calls{};
    // The blocks of the chains read in the file, each written back at its place.
    std::vector<cmake::PlacedBlock> placed{};
};

// The rewrite of the target `loaded`, defined in `text` (its definition file before the changes), into
// `edited`: the calls of target_calls, where the lines of each branch of a recognized chain other than its
// unlocked calls and its blank lines (its locked calls and comments) are written back as they are at the top of
// the branch; those of an `if` removed by an edit (left with no term) become unconditional; a recognized chain is
// written back at its place, with the comment lines directly above it, unless nothing is left in the chain (then
// they are removed with it); a chain added by an edit follows the unconditional calls; the comment lines directly
// above an unconditional call move above the new call of its command.
TargetRewrite target_rewrite(const Target& loaded, const Target& edited, std::string_view text);

// Rewrites the changed and deleted options of the loaded project in the file of their call (B8).
void rewrite_options(const Project& loaded, const Project& pending, ProjectWorkspace& workspace);

// Adds the new options of the pending project, not written yet, to the top-level file (B8).
void add_new_options(const Project& pending, ProjectWorkspace& workspace);

// Rewrites the `add_subdirectory` call of each directory whose condition changed in its parent file (B7).
void write_directory_conditions(const Project& loaded, const PendingProject& pending, ProjectWorkspace& workspace);

}  // namespace agentic_cmake::tool
