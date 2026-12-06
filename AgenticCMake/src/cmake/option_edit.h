#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace agentic_cmake::cmake {

// An `option(<name> "<help>" <ON|OFF>)` switch, as the app writes it.
struct OptionCall {
    std::string name;
    std::string help;
    bool default_on = false;

    bool operator==(const OptionCall&) const = default;
};

// The text of the call `option(<name> "<help>" <ON|OFF>)`, the help quoted with `\"` and `\\`
// escapes, without newline.
std::string option_call_text(const OptionCall& option);

// The top-level CMake file `text` with the call of `option` on its own line after the last
// unconditional `option()` call, else after the `project()` call, else at the top. A call is
// unconditional when it is not inside an `if()`, `foreach()`, `while()`, `function()` or
// `macro()` body.
std::string add_option(std::string_view text, const OptionCall& option);

// `text` where the call that starts on the 1-based `first_line` (up to its last line) is replaced
// by the call of `option` on one line, or removed with its lines when there is no option. Every
// other line is kept.
std::string replace_option(std::string_view text, int first_line, const std::optional<OptionCall>& option);

}  // namespace agentic_cmake::cmake
