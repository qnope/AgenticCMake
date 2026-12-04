// Real test of T2: parses CMake files (or a built-in sample) and prints their calls.
#include "cmake/command_parser.h"
#include <fstream>
#include <iostream>
#include <sstream>
using namespace agentic_cmake::cmake;
static const char* kind(ArgumentKind k) {
    return k == ArgumentKind::Quoted ? "Q" : k == ArgumentKind::Bracket ? "B" : "U";
}
static void dump(std::string_view text, const Variables& vars) {
    for (const auto& c : parse_commands(text)) {
        std::cout << "L" << c.line << " " << c.name << " raw:";
        for (const auto& a : c.arguments) std::cout << " " << kind(a.kind) << "<" << a.value << ">";
        std::cout << "\n     expanded:";
        for (const auto& s : expand_arguments(c.arguments, vars)) std::cout << " <" << s << ">";
        std::cout << "\n";
    }
}
int main(int argc, char** argv) {
    Variables vars{{"LIBS", "a;b"}, {"LIST", "a;b"}};
    if (argc < 2) {
        std::string s;
        std::stringstream ss; ss << std::cin.rdbuf(); s = ss.str();
        dump(s, vars);
        return 0;
    }
    for (int i = 1; i < argc; ++i) {
        std::ifstream f(argv[i]);
        std::stringstream ss; ss << f.rdbuf();
        std::cout << "=== " << argv[i] << "\n";
        dump(ss.str(), vars);
    }
}
