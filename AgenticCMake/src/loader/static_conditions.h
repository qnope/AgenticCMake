#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "cmake/block_condition.h"
#include "loader/static_scopes.h"
#include "model/project.h"

namespace agentic_cmake::loader {

// An `if` / `elseif` / `else` chain whose values the app can edit: the target that its calls set, and the
// condition of each branch (none for the `else`).
struct RecognizedChain {
    std::string target{};
    cmake::ChainConditions conditions{};
};

// The chain of the if() block `branches` of `calls` when parse_block_condition recognizes, with
// `declared_options`, the condition of its `if` and of each `elseif`, and its bodies hold at least one call,
// and only `target_*` calls of is_settings_command but target_precompile_headers whose first argument is the
// same target name, written without variable; no chain otherwise (another command, a nested block, another target, no endif).
std::optional<RecognizedChain> recognized_chain(const Calls& calls, const IfBranches& branches,
                                                const cmake::OptionNames& declared_options);

// The lines of the if() block `branches` of `calls`, read from `file` whose text is `text`: from its `if` to
// the last line of its `endif`.
model::ChainLines chain_lines(const Calls& calls, const IfBranches& branches, std::string file, std::string_view text);

}  // namespace agentic_cmake::loader
