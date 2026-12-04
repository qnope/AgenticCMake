#pragma once

#include <cstddef>
#include <span>
#include <string_view>
#include <vector>

#include "cmake/command_parser.h"

#include "loader/static_commands.h"

namespace agentic_cmake::loader {

using Calls = std::vector<cmake::CommandCall>;

// The index of the call that closes the block opened at `begin` (`open` ... `close`), or `end`.
std::size_t block_end(const Calls& calls, std::size_t begin, std::size_t end, std::string_view open,
                      std::string_view close);

// The calls that start the branches of the if() at `begin` (if, elseif, else), and its endif (or `end`).
struct IfBranches {
    std::vector<std::size_t> heads;
    std::size_t endif = 0;
};

IfBranches if_branches(const Calls& calls, std::size_t begin, std::size_t end);

// The scope after an if() whose branches cannot be decided: `base` is the scope before it, and
// `outcomes` the scopes after reading each undecided branch from `base`. A variable that a branch
// sets, changes or unsets is unknown, and so is a cache entry or a PARENT_SCOPE value that a branch changes.
Scope merge_undecided_branches(Scope base, std::span<const Scope> outcomes);

// The scope of `parent` after reading its child directory, whose scope ended as `child`: the cache is
// shared, so a name whose cache entry the child created, changed or removed takes its new cache value
// in the parent (undefined when removed, unknown when maybe changed), unless the parent holds a normal
// value of that name; then the values that the child set or unset with PARENT_SCOPE reach the parent.
Scope merge_child_directory(Scope parent, const Scope& child);

}  // namespace agentic_cmake::loader
