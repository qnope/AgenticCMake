#include <filesystem>
#include <iostream>
import agentic_cmake.cmake.build_folder;
namespace ac = agentic_cmake::cmake;
int main(int argc, char** argv) {
    if (argc == 2) {
        auto d = ac::default_build_folder(argv[1]);
        std::cout << "default: " << (d ? d->string() : std::string("<none>")) << "\n";
        return 0;
    }
    auto r = ac::check_build_folder(argv[1], argv[2]);
    std::cout << (r ? std::string("VALID") : "INVALID: " + r.error()) << "\n";
}
