// Usage: expand <text> [NAME=value ...] -- prints the expansion of <text> between [ ].
#include "cmake/variable_expansion.h"
#include <cstdio>
#include <string>
int main(int argc, char** argv) {
    if (argc < 2) { std::fprintf(stderr, "usage: expand <text> [NAME=value...]\n"); return 2; }
    agentic_cmake::cmake::Variables vars;
    for (int i = 2; i < argc; ++i) {
        std::string kv = argv[i];
        auto eq = kv.find('=');
        vars[kv.substr(0, eq)] = eq == std::string::npos ? "" : kv.substr(eq + 1);
    }
    std::printf("[%s]\n", agentic_cmake::cmake::expand_variables(argv[1], vars).c_str());
}
