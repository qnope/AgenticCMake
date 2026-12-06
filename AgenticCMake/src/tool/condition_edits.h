#pragma once

#include <cstddef>
#include <optional>
#include <string_view>
#include <variant>

#include "cmake/block_condition.h"
#include "model/pending_project.h"
#include "tool/fwd_decls.h"

namespace agentic_cmake::tool {

// The value is unconditional: outside any chain.
struct NoBlock {
    friend bool operator==(const NoBlock&, const NoBlock&) = default;
};

// The value goes in a new `if()` block with this condition.
struct NewBlock {
    cmake::BlockCondition condition{};

    friend bool operator==(const NewBlock&, const NewBlock&) = default;
};

// The value goes in a branch of the existing chain `chain` (an index in Target::chains): an `elseif` with
// this condition, or the `else` when there is no condition.
struct ChainBranchRequest {
    std::size_t chain = 0;
    std::optional<cmake::BlockCondition> condition{};

    friend bool operator==(const ChainBranchRequest&, const ChainBranchRequest&) = default;
};

using BlockRequest = std::variant<NoBlock, NewBlock, ChainBranchRequest>;

// Where a value of a target goes: its block, and its configuration term, if any.
struct ConditionRequest {
    BlockRequest block{};
    std::optional<cmake::ConfigurationTerm> configuration{};

    friend bool operator==(const ConditionRequest&, const ConditionRequest&) = default;
};

// Moves the declared value at `index` of a category of a target to the block of `request`, with its
// configuration term. A new block whose condition is the one of a chain of a single branch joins that chain,
// else a new chain is added at the end; an `elseif` whose condition is the one of a branch of the chain joins
// that branch, a new `elseif` goes before the `else`, a new `else` at the end of the chain. Refused for a
// locked value, an external target, an option that is not declared, a term with an empty list, and a new
// block or `elseif` with no term.
EditResult set_condition(const PendingProject& pending, std::string_view target, SettingCategory category,
                         std::size_t index, const ConditionRequest& request);

// Sets the condition of the add_subdirectory call of the directory `source_path`, or makes it unconditional.
// Refused for the top-level directory, an external directory, a directory whose condition is not editable,
// an option that is not declared, a term with an empty list, and a condition with no term.
EditResult set_directory_condition(const PendingProject& pending, std::string_view source_path,
                                   const std::optional<cmake::BlockCondition>& condition);

}  // namespace agentic_cmake::tool
