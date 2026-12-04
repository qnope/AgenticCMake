#pragma once

#include <set>
#include <string>
#include <vector>

#include "cmake/command_parser.h"
#include "cmake/variable_expansion.h"

namespace agentic_cmake::cmake {

// The value of an `if()` condition read without running cmake.
enum class Condition { True, False, Undecided };

// Names of CMake variables.
using VariableNames = std::set<std::string, std::less<>>;

// The value of the condition `if(arguments)` with the CMake rules, `variables` holding the variables
// in scope and `set_names` the names that the project's files set somewhere: such a name absent
// from `variables` is undefined (`DEFINED` false, false, empty value), as in cmake. Variable references are expanded first; a quoted or
// bracket argument is never dereferenced nor read as a keyword. Supported: the constants, variable
// names, `NOT`, `AND`, `OR`, parentheses, `DEFINED`, `STREQUAL`, `EQUAL`, `LESS`, `GREATER`,
// `LESS_EQUAL`, `GREATER_EQUAL`, `VERSION_LESS`, `VERSION_GREATER` and `VERSION_EQUAL`.
// Undecided: a variable neither in `variables` nor in `set_names` (a bare name, `${NAME}`, or a comparison operand that
// looks like a variable name: upper case or with a `_`), any other operator, and a malformed
// condition; unless `AND` or `OR` is decided by its other side.
Condition evaluate_condition(const std::vector<Argument>& arguments, const Variables& variables,
                             const VariableNames& set_names = {});

}  // namespace agentic_cmake::cmake
