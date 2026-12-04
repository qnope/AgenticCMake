#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "cmake/variable_expansion.h"

namespace agentic_cmake::cmake {

// How an argument is written in the file.
enum class ArgumentKind { Unquoted, Quoted, Bracket };

// One argument of a command call, as written: escapes are resolved, variable references and
// `;` lists are not.
struct Argument {
    std::string value;
    ArgumentKind kind = ArgumentKind::Unquoted;

    bool operator==(const Argument&) const = default;
};

// One command call: `name(arguments)`.
struct CommandCall {
    std::string name;  // lower case
    std::vector<Argument> arguments;
    int line = 0;  // 1-based line of the name

    bool operator==(const CommandCall&) const = default;
};

// The command calls of the CMake file `text`, in order; comments are skipped. A nested `(` or `)`
// in a call is an unquoted argument of its own, as in `if((A) OR B)`.
std::vector<CommandCall> parse_commands(std::string_view text);

// The arguments of a call as CMake sees them: unquoted arguments are expanded with `variables`
// and split on `;` (empty items dropped), quoted ones are expanded and stay one argument, bracket
// ones are kept as they are.
std::vector<std::string> expand_arguments(const std::vector<Argument>& arguments,
                                          const Variables& variables);

}  // namespace agentic_cmake::cmake
