#pragma once

#include <cstddef>
#include <expected>
#include <optional>
#include <string>
#include <string_view>

#include "cmake/block_condition.h"
#include "cmake/option_edit.h"
#include "model/pending_project.h"
#include "tool/fwd_decls.h"

namespace agentic_cmake::tool {

// Accepts `name` as the name of a new option of `project` (B16): not empty, only `A-Z a-z 0-9 _`, no leading
// digit, and no declared option of that name other than `own_name` (the option being renamed, if any).
std::expected<void, std::string> check_option_name(const Project& project, std::string_view name,
                                                   std::string_view own_name = {});

// Adds `option` to the declared options of the pending project, to write at the next Apply (B16).
EditResult create_option(const PendingProject& pending, const cmake::OptionCall& option);

// Changes the name, help and default of the editable declared option `name` (B17); a new name renames the option
// term in every recognized condition of the targets and directories, which are marked changed.
EditResult edit_option(const PendingProject& pending, std::string_view name, const cmake::OptionCall& option);

// Removes the editable declared option `name` and its term from every recognized condition (B18), as
// chain_without_option does for the chains; a directory condition left with no term becomes no condition.
EditResult delete_option(const PendingProject& pending, std::string_view name);

// True when `condition` has the option term `name`, negated or not.
bool uses_option(const std::optional<cmake::BlockCondition>& condition, std::string_view name);

// `condition` without the option term `name`; no condition when no term is left.
std::optional<cmake::BlockCondition> condition_without_option(cmake::BlockCondition condition,
                                                              std::string_view name);

// `chain` with the option term `name` renamed `new_name` in every branch.
cmake::ChainConditions chain_with_option_renamed(cmake::ChainConditions chain, std::string_view name,
                                                 std::string_view new_name);

// A chain once an option is deleted: `always_true` is its first `if` / `elseif` branch left with no term, if
// any. The branches after it are dropped with their values; an `elseif` left with no term becomes the `else`,
// and an `if` left with no term makes the values of its branch unconditional (`chain` is then empty).
struct ChainWithoutOption {
    cmake::ChainConditions chain{};
    std::optional<std::size_t> always_true{};
};
ChainWithoutOption chain_without_option(cmake::ChainConditions chain, std::string_view name);

}  // namespace agentic_cmake::tool
