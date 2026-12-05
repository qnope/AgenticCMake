// Small CLI: manifest_tool add|remove <port> <file or -empty->  -> prints result to stdout
#include "vcpkg/vcpkg_manifest.h"
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
int main(int argc, char** argv) {
    if (argc != 4) { std::cerr << "usage: add|remove port file\n"; return 2; }
    std::string text;
    if (std::string(argv[3]) != "-empty-") {
        std::ifstream in(argv[3], std::ios::binary);
        std::stringstream ss; ss << in.rdbuf(); text = ss.str();
    }
    std::string op = argv[1];
    std::cout << (op == "add" ? vcpkg::add_port(text, argv[2]) : vcpkg::remove_port(text, argv[2]));
    return 0;
}
