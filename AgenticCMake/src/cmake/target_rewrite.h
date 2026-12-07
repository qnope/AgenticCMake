#pragma once

#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace agentic_cmake::cmake {

// A range of 1-based lines, both ends included.
struct LineRange {
    int first_line = 0;
    int last_line = 0;
};

// The calls that define one target in a `CMakeLists.txt`, by their 1-based first lines.
struct TargetCallLines {
    int add_line = 0;                    // the `add_*` call
    std::vector<int> call_lines{};       // the unlocked `target_*` calls
    // the lines removed whole: the recognized chains, each from its `if` (or the comment above it that
    // moves with it) to its `endif`, and the comments that move with a call
    std::vector<LineRange> chain_ranges{};
};

// A block (a chain) written back at its place: in front of the 1-based `line` of the text, a removed line.
struct PlacedBlock {
    int line = 0;
    std::string text{};  // without final newline
};

// `text` with the `add_*` call and the unlocked calls of a target removed (each up to its
// `call_last_line`), its chains removed (every line of each range), and `new_calls` (the text of
// each call or chain block, without final newline) written one per line in place of the `add_*`
// call. The unlocked alias calls of the target in `text` (`add_library(<alias> ALIAS <target>)` or
// `add_executable(...)`, not in an `if()`, `foreach()`, `while()`, `function()` or `macro()` body,
// with no `${`, `$<` or `@`) are removed too; the locked ones are kept. The new calls are written
// in this order: the `add_*` call first, then the alias calls in their given order, then
// `target_sources`, `target_include_directories`, `target_compile_definitions`,
// `target_compile_options`, `target_compile_features`, `target_precompile_headers`, `target_link_libraries`, then the chain
// blocks (`if(...)` ... `endif()`) in their given order. Every other line is kept. No new call (a
// deleted target) removes the calls and the chains and writes nothing in their place. Each of
// `placed` (the chains read in the text) is written at its own line instead.
std::string rewrite_target(std::string_view text, const TargetCallLines& lines,
                           const std::vector<std::string>& new_calls, const std::vector<PlacedBlock>& placed = {});

// The command name of the call text `call` (what comes before its `(`), after the blank and comment lines
// above it.
std::string_view call_command(std::string_view call);

// The 1-based lines of `text` that rewrite_target removes: the lines of the calls and chains of `lines`, and
// each kept blank line that would follow another blank line once they are removed (`inserting`: whether new
// calls take the place of the `add_*` call; `placed_lines`: the lines where placed blocks are written).
std::set<int> rewritten_lines(std::string_view text, const TargetCallLines& lines, bool inserting,
                              const std::vector<int>& placed_lines = {});

// `text` followed by one blank line and `calls`, one per line; a text without final newline gets
// one, an empty text gets the calls only.
std::string append_calls(std::string_view text, const std::vector<std::string>& calls);

// `text` with `add_subdirectory(<name>)` appended as by `append_calls`, unless the text already
// has an `add_subdirectory` call of `name`.
std::string append_subdirectory(std::string_view text, std::string_view name);

}  // namespace agentic_cmake::cmake
