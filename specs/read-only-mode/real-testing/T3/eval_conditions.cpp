// Reads a CMake file; the set(NAME VALUE) calls give the known variables, each if() is evaluated.
#include <fstream>
#include <iostream>
#include <sstream>
#include "cmake/command_parser.h"
#include "cmake/condition.h"
using namespace agentic_cmake::cmake;
int main(int argc, char** argv) {
    std::ifstream in(argv[1]);
    std::stringstream ss; ss << in.rdbuf();
    Variables vars;
    for (const auto& call : parse_commands(ss.str())) {
        if (call.name == "set" && call.arguments.size() == 2)
            vars[call.arguments[0].value] = call.arguments[1].value;
        else if (call.name == "set" && call.arguments.size() == 1)
            vars[call.arguments[0].value] = "";
        else if (call.name == "if") {
            auto r = evaluate_condition(call.arguments, vars);
            std::cout << call.line << " " << (r == Condition::True ? "TRUE" : r == Condition::False ? "FALSE" : "UNDECIDED") << "\n";
        }
    }
}
