#pragma once

#include <string>
#include <string_view>

namespace agentic_cmake::cmake {

// The top-level CMake file `text` with `find_package(<package> CONFIG REQUIRED)` on its own line
// after the last unconditional `find_package` call, else after the `project()` call, else at the
// top. `text` as it is when an unconditional `find_package(<package> ...)` exists. A call is
// unconditional when it is not inside an `if()`, `foreach()`, `while()`, `function()` or
// `macro()` body.
std::string add_find_package(std::string_view text, std::string_view package);

// `text` without the lines of its unconditional `find_package(<package> ...)` calls.
std::string remove_find_package(std::string_view text, std::string_view package);

}  // namespace agentic_cmake::cmake
