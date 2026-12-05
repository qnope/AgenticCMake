// manifest_tool add|remove <port> <file or -empty->
// stdout: new text; on error: "ERROR: <message>" on stderr, exit 1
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
    auto r = op == "add" ? vcpkg::add_port(text, argv[2]) : vcpkg::remove_port(text, argv[2]);
    if (!r) { std::cerr << "ERROR: " << r.error() << "\n"; return 1; }
    std::cout << *r;
    return 0;
}
