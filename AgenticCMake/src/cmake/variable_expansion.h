#pragma once

#include <map>
#include <string>
#include <string_view>

namespace agentic_cmake::cmake {

// The CMake variables in scope: name to value.
using Variables = std::map<std::string, std::string, std::less<>>;

// `text` where each `${NAME}` is replaced by the value of NAME in `variables`, nested references
// (`${A_${B}}`) expanded from the inside out; a variable not in `variables` gives an empty string.
// A `$` that starts no reference, and a `${` never closed, are kept as they are.
std::string expand_variables(std::string_view text, const Variables& variables);

}  // namespace agentic_cmake::cmake
