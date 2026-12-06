#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace agentic_cmake::cmake {

// The calls that define one target in a `CMakeLists.txt`, by their 1-based first lines.
struct TargetCallLines {
    int add_line = 0;             // the `add_*` call
    std::vector<int> call_lines;  // the unlocked `target_*` calls
};

// `text` with the `add_*` call and the unlocked calls of a target removed (each up to its
// `call_last_line`), and `new_calls` (the text of each call, without final newline) written one
// per line in place of the `add_*` call. The unlocked alias calls of the target in `text`
// (`add_library(<alias> ALIAS <target>)` or `add_executable(...)`, not in an `if()`, `foreach()`,
// `while()`, `function()` or `macro()` body, with no `${`, `$<` or `@`) are removed too; the
// locked ones are kept. The new calls are written in this order: the `add_*` call first, then the
// alias calls in their given order, then `target_sources`,
// `target_include_directories`, `target_compile_definitions`, `target_compile_options`,
// `target_compile_features` and `target_link_libraries`. Every other line is kept. No new call
// (a deleted target) removes the calls and writes nothing in their place.
std::string rewrite_target(std::string_view text, const TargetCallLines& lines,
                           const std::vector<std::string>& new_calls);

// `text` followed by one blank line and `calls`, one per line; a text without final newline gets
// one, an empty text gets the calls only.
std::string append_calls(std::string_view text, const std::vector<std::string>& calls);

// `text` with `add_subdirectory(<name>)` appended as by `append_calls`, unless the text already
// has an `add_subdirectory` call of `name`.
std::string append_subdirectory(std::string_view text, std::string_view name);

}  // namespace agentic_cmake::cmake
