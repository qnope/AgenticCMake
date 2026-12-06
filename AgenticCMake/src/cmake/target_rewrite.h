#pragma once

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
    std::vector<int> call_lines;         // the unlocked `target_*` calls
    std::vector<LineRange> chain_ranges; // the recognized chains, each from its `if` to its `endif`
};

// `text` with the `add_*` call and the unlocked calls of a target removed (each up to its
// `call_last_line`), its chains removed (every line of each range), and `new_calls` (the text of
// each call or chain block, without final newline) written one per line in place of the `add_*`
// call: the `add_*` call first, then `target_sources`, `target_include_directories`,
// `target_compile_definitions`, `target_compile_options`, `target_compile_features`,
// `target_link_libraries`, then the chain blocks (`if(...)` ... `endif()`) in their given order.
// Every other line is kept. No new call (a deleted target) removes the calls and the chains and
// writes nothing in their place.
std::string rewrite_target(std::string_view text, const TargetCallLines& lines,
                           const std::vector<std::string>& new_calls);

// `text` followed by one blank line and `calls`, one per line; a text without final newline gets
// one, an empty text gets the calls only.
std::string append_calls(std::string_view text, const std::vector<std::string>& calls);

// `text` with `add_subdirectory(<name>)` appended as by `append_calls`, unless the text already
// has an `add_subdirectory` call of `name`.
std::string append_subdirectory(std::string_view text, std::string_view name);

}  // namespace agentic_cmake::cmake
