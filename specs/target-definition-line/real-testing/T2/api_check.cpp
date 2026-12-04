// Uses the public API: definition_location (line 0, line N, unknown) and call_last_line edge cases.
#include <iostream>
#include "cmake/call_extent.h"
#include "gui/main_window.h"
using namespace agentic_cmake;
static void show(const char* what, const std::optional<gui::FileLocation>& l) {
    std::cout << what << ": ";
    if (!l) { std::cout << "no location\n"; return; }
    std::cout << l->file << " first=" << l->first_line << " last=" << l->last_line << "\n";
}
static void ext(const char* what, std::string_view t, int line) {
    auto r = cmake::call_last_line(t, line);
    std::cout << what << " (line " << line << "): " << (r ? std::to_string(*r) : "nothing") << "\n";
}
int main() {
    const std::string text = "# c\nadd_library(z STATIC\n  a.cpp\n  \"q\\\")\" #[=[ ) ]=]\n  [=[ ]] ) ]=]\n)\nmessage(x)\n";
    model::Target zero{.name = "zero", .definition_file = "z/CMakeLists.txt", .definition_line = 0};
    model::Target two{.name = "two", .definition_file = "z/CMakeLists.txt", .definition_line = 2};
    model::Project p({}, {zero, two});
    auto read = [&](const std::filesystem::path&) { return text; };
    show("line 0 target", gui::definition_location(p, "/src", "zero", read));
    show("line 2 target", gui::definition_location(p, "/src", "two", read));
    show("unknown target", gui::definition_location(p, "/src", "nope", read));
    ext("one-line call", "add_library(a STATIC)", 1);
    ext("multi-line with escaped quote, bracket comment, [=[ ]] ) ]=]", text, 2);
    ext("nested if((A) AND (B)) over lines", "if((A)\n AND\n (B))\nendif()\n", 1);
    ext("unclosed", "add_library(a\n b.cpp\n c.cpp\n", 1);
    ext("out of range", text, 0); ext("out of range", text, -1); ext("out of range", text, 99);
}
