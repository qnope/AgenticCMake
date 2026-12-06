#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "cmake/command_parser.h"

// The helpers of the edits that rewrite whole command calls of a CMake text: the calls with their lines, the
// lines of the text, and the arguments written back as text.
namespace agentic_cmake::cmake {

// A call of the text, with its last line and whether it is outside any `if()`, `foreach()`, `while()`,
// `function()` or `macro()` body.
struct LocatedCall {
    CommandCall call;
    int last_line = 0;
    bool unconditional = false;
};

// The calls of `text`, in order.
std::vector<LocatedCall> located_calls(std::string_view text);

// The lines of a text, each with its newline when it has one.
class Lines {
public:
    explicit Lines(std::string_view text);

    // Replaces the lines `first` to `last` (1-based) by `call` with the indentation of line `first`, or removes
    // them when there is no call.
    void replace(int first, int last, const std::optional<std::string>& call);

    // Inserts `line` (with its newline) after the line `after`, 0 for the top.
    void insert_after(int after, const std::string& line);

    [[nodiscard]] std::string text() const;

private:
    std::vector<std::string> lines_;
};

// The argument as it is written: quoted with `\"` and `\\` escapes, in brackets, or as it is.
std::string argument_text(const Argument& argument);

// The arguments as they are written, separated by spaces.
std::string joined(const std::vector<Argument>& arguments);

Argument unquoted(std::string_view value);

}  // namespace agentic_cmake::cmake
