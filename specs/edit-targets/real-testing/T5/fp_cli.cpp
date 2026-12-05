// Small CLI over the public interface: fp_cli add|remove <package> <file>  -> prints the result on stdout.
#include "cmake/find_package_edit.h"
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
int main(int argc, char** argv) {
    if (argc != 4) { std::cerr << "usage: fp_cli add|remove <package> <file>\n"; return 2; }
    std::ifstream in(argv[3], std::ios::binary);
    std::stringstream ss; ss << in.rdbuf();
    const std::string mode = argv[1];
    std::string out = mode == "add" ? agentic_cmake::cmake::add_find_package(ss.str(), argv[2])
                                    : agentic_cmake::cmake::remove_find_package(ss.str(), argv[2]);
    std::cout << out;
    return 0;
}
