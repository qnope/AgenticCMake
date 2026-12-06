#include "loader/static_conditions.h"

#include <algorithm>
#include <cstddef>
#include <ranges>
#include <vector>

#include "cmake/call_extent.h"
#include "loader/static_target_settings.h"

namespace agentic_cmake::loader {
namespace {

using BranchCondition = std::optional<cmake::BlockCondition>;  // none for the `else`

// The condition of the branch that `head` starts; nothing when it is not recognized.
std::optional<BranchCondition> branch_condition(const cmake::CommandCall& head,
                                                const cmake::OptionNames& declared_options) {
    if (head.name == "else") {
        return BranchCondition{};
    }
    auto condition = cmake::parse_block_condition(head.arguments, declared_options);
    return condition ? std::optional<BranchCondition>{std::move(condition)} : std::nullopt;
}

// Whether `call` is a `target_*` call of the target `target`, named without variable; a
// target_precompile_headers call is not, so that it stays locked in any block.
bool is_settings_call_of(const cmake::CommandCall& call, const std::string& target) {
    return is_settings_command(call.name) && call.name != "target_precompile_headers" && !call.arguments.empty() && !has_variable(call.arguments.front()) &&
           call.arguments.front().value == target;
}

// The indices of the calls in the bodies of the branches of `branches`.
std::vector<std::size_t> body_calls(const IfBranches& branches) {
    return std::views::iota(branches.heads.front() + 1, branches.endif) |
           std::views::filter([&](std::size_t index) { return !std::ranges::contains(branches.heads, index); }) |
           std::ranges::to<std::vector>();
}

}  // namespace

std::optional<RecognizedChain> recognized_chain(const Calls& calls, const IfBranches& branches,
                                                const cmake::OptionNames& declared_options) {
    if (branches.endif >= calls.size()) {
        return std::nullopt;
    }
    const auto body = body_calls(branches);
    if (body.empty() || calls[body.front()].arguments.empty()) {
        return std::nullopt;
    }
    RecognizedChain chain{.target = calls[body.front()].arguments.front().value};
    if (!std::ranges::all_of(body, [&](std::size_t index) { return is_settings_call_of(calls[index], chain.target); })) {
        return std::nullopt;
    }
    for (const auto head : branches.heads) {
        auto condition = branch_condition(calls[head], declared_options);
        if (!condition) {
            return std::nullopt;
        }
        chain.conditions.push_back(std::move(*condition));
    }
    return chain;
}

model::ChainLines chain_lines(const Calls& calls, const IfBranches& branches, std::string file, std::string_view text) {
    const auto endif_line = calls.at(branches.endif).line;
    std::vector<model::BodyLines> bodies;
    for (std::size_t branch = 0; branch < branches.heads.size(); ++branch) {
        const auto head_line = calls.at(branches.heads[branch]).line;
        const auto next = branch + 1 < branches.heads.size() ? branches.heads[branch + 1] : branches.endif;
        bodies.push_back({.first_line = cmake::call_last_line(text, head_line).value_or(head_line) + 1,
                          .last_line = calls.at(next).line - 1});
    }
    return {.file = std::move(file),
            .first_line = calls.at(branches.heads.front()).line,
            .last_line = cmake::call_last_line(text, endif_line).value_or(endif_line),
            .bodies = std::move(bodies)};
}

}  // namespace agentic_cmake::loader
