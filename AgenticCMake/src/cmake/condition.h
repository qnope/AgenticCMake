#pragma once

#include <vector>

#include "cmake/command_parser.h"
#include "cmake/variable_expansion.h"

namespace agentic_cmake::cmake {

// The value of an `if()` condition read without running cmake.
enum class Condition { True, False, Undecided };

// The value of the condition `if(arguments)` with the CMake rules, `variables` holding every
// variable that the project's files set. Variable references are expanded first; a quoted or
// bracket argument is never dereferenced nor read as a keyword. Supported: the constants, variable
// names, `NOT`, `AND`, `OR`, parentheses, `DEFINED`, `STREQUAL`, `EQUAL`, `LESS`, `GREATER`,
// `LESS_EQUAL`, `GREATER_EQUAL`, `VERSION_LESS`, `VERSION_GREATER` and `VERSION_EQUAL`.
// Undecided: a variable not in `variables` (a bare name, `${NAME}`, or a comparison operand that
// looks like a variable name: upper case or with a `_`), any other operator, and a malformed
// condition; unless `AND` or `OR` is decided by its other side.
Condition evaluate_condition(const std::vector<Argument>& arguments, const Variables& variables);

}  // namespace agentic_cmake::cmake
