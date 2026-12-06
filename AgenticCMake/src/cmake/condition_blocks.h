#pragma once

#include <string>
#include <vector>

#include "cmake/block_condition.h"

namespace agentic_cmake::cmake {

// The call texts of each branch of a chain, in the order of its branches; a call text may span
// several lines, joined by "\n" without a final newline.
using BranchCalls = std::vector<std::vector<std::string>>;

// The block text of `chain` around the calls of each branch: `if(<c0>)`, `elseif(<ck>)`, `else()`
// (a branch without condition) and `endif()` each on its own line, every line of every call
// indented by 4 spaces under its branch, lines joined by "\n" without a final newline. A branch
// with no call is written empty when a later branch has calls, the trailing branches with no call
// are dropped, and a chain with no call at all gives an empty text.
std::string condition_block_text(const ChainConditions& chain, const BranchCalls& calls);

}  // namespace agentic_cmake::cmake
