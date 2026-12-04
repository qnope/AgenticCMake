// Small user program: url_tool <url> [relative path...]
#include "loader/remote_url.h"
#include <iostream>
int main(int argc, char** argv) {
    if (argc < 2) { std::cerr << "usage: url_tool <url> [relative path...]\n"; return 2; }
    const auto root = agentic_cmake::loader::root_cmakelists_url(argv[1]);
    std::cout << "input: " << argv[1] << "\nroot:  " << root << "\n";
    int rc = 0;
    for (int i = 2; i < argc; ++i) {
        const auto f = agentic_cmake::loader::file_url(root, argv[i]);
        if (f) std::cout << "  " << argv[i] << " -> " << *f << "\n";
        else { std::cout << "  " << argv[i] << " -> ERROR: " << f.error() << "\n"; rc = 1; }
    }
    return rc;
}
