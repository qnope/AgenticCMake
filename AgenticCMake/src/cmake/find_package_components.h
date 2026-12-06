#pragma once

#include <string>
#include <string_view>
#include <vector>

// The components of the single unconditional `find_package(<package> ... COMPONENTS ...)` call of a top-level
// CMake file, as for `find_package(Qt6 REQUIRED COMPONENTS Widgets Network)`. A call is unconditional when it is
// not inside an `if()`, `foreach()`, `while()`, `function()` or `macro()` body. An edited call is written again
// on one line.
namespace agentic_cmake::cmake {

// `text` where the first unconditional `find_package(<package> ...)` call holds each of `components` once, the
// missing ones appended after its existing components (a `COMPONENTS` keyword added when it has none). Without
// such a call, `find_package(<package> REQUIRED COMPONENTS <components>)` on its own line where
// `add_find_package` adds a call.
std::string add_find_package_components(std::string_view text, std::string_view package,
                                        const std::vector<std::string>& components);

// `text` where the `COMPONENTS` of the first unconditional `find_package(<package> ...)` call no longer hold
// `components`; the lines of the call are removed when no component is left.
std::string remove_find_package_components(std::string_view text, std::string_view package,
                                           const std::vector<std::string>& components);

}  // namespace agentic_cmake::cmake
