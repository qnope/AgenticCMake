// Prints the arguments that parse_commands gives for each if() of a file.
#include <fstream>
#include <iostream>
#include <sstream>
#include "cmake/command_parser.h"
using namespace agentic_cmake::cmake;
int main(int argc, char** argv) {
    std::ifstream in(argv[1]); std::stringstream ss; ss << in.rdbuf();
    for (const auto& call : parse_commands(ss.str())) {
        std::cout << call.line << " " << call.name << ":";
        for (const auto& a : call.arguments) std::cout << " [" << a.value << "]";
        std::cout << "\n";
    }
}
