#include "cmake/condition_blocks.h"

#include <cstddef>
#include <string_view>

namespace agentic_cmake::cmake {

namespace {

constexpr std::string_view Indent = "    ";

// The calls of branch `index`, none when `calls` does not reach it.
std::vector<std::string> calls_of(const BranchCalls& calls, std::size_t index) {
    return index < calls.size() ? calls[index] : std::vector<std::string>{};
}

// The number of branches to write: up to the last one that has calls.
std::size_t written_branch_count(const ChainConditions& chain, const BranchCalls& calls) {
    std::size_t count = 0;
    for (std::size_t index = 0; index < chain.size(); ++index) {
        if (!calls_of(calls, index).empty()) {
            count = index + 1;
        }
    }
    return count;
}

// The opening line of branch `index`: `if(<c>)`, `elseif(<c>)` or `else()`.
std::string branch_line(const ChainConditions& chain, std::size_t index) {
    const auto& condition = chain[index];
    if (!condition) {
        return "else()";
    }
    return (index == 0 ? "if(" : "elseif(") + block_condition_text(*condition) + ")";
}

// `call` with every line indented by 4 spaces.
std::string indented(std::string_view call) {
    std::string result{Indent};
    for (const char character : call) {
        result += character;
        if (character == '\n') {
            result += Indent;
        }
    }
    return result;
}

}  // namespace

std::string condition_block_text(const ChainConditions& chain, const BranchCalls& calls) {
    const auto count = written_branch_count(chain, calls);
    if (count == 0) {
        return {};
    }
    std::string text;
    for (std::size_t index = 0; index < count; ++index) {
        text += branch_line(chain, index) + "\n";
        for (const auto& call : calls_of(calls, index)) {
            text += indented(call) + "\n";
        }
    }
    return text + "endif()";
}

}  // namespace agentic_cmake::cmake
