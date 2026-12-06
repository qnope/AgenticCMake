#pragma once

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "cmake/block_condition.h"
#include "cmake/command_parser.h"
#include "loader/static_scopes.h"
#include "loader/static_variables.h"
#include "model/project.h"

namespace agentic_cmake::loader {

// The option that the `option()` call `call` of `file` declares, its arguments expanded as `values`
// (no option when its name is unknown); editable when the call is outside any block (`in_block` false)
// and its name and help are written without variable.
std::optional<model::DeclaredOption> declared_option(const cmake::CommandCall& call, const Values& values,
                                                     std::string_view file, bool in_block);

// The condition of the if() block `branches` when it holds only one call, an add_subdirectory(), with no
// elseif() nor else(), and parse_block_condition recognizes its condition with `declared_options`.
std::optional<cmake::BlockCondition> subdirectory_block_condition(const Calls& calls, const IfBranches& branches,
                                                                  const cmake::OptionNames& declared_options);

// A file of the project, relative to the project root, with its text.
struct ListFile {
    std::string path{};
    std::string text{};
};

// A call that names an option outside the conditions that the app edits: it is reported, never changed.
struct OptionUse {
    std::string file{};
    int line = 0;

    friend bool operator==(const OptionUse&, const OptionUse&) = default;
};

// The locked uses of `option` in `files` (in the order of reading): each call, other than the option()
// call of `option` and the if() / elseif() conditions that parse_block_condition recognizes with
// `declared_options`, that names the option, as a bare name in if(), elseif() or while(), or as `${NAME}`.
std::vector<OptionUse> locked_option_uses(std::span<const ListFile> files, const model::DeclaredOption& option,
                                          const cmake::OptionNames& declared_options);

}  // namespace agentic_cmake::loader
