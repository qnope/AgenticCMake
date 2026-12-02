#include <cstdio>
#include <filesystem>
import agentic_cmake.cmake.cmake_cache;
int main(int argc, char** argv) {
    auto r = agentic_cmake::cmake::read_cmake_cache(argv[1]);
    if (!r) { std::printf("ERROR: %s\n", r.error().c_str()); return 1; }
    for (auto& e : *r)
        std::printf("%s|%s|%s|adv=%d|help=%s\n", e.name.c_str(), e.type.c_str(), e.value.c_str(), e.advanced, e.help.c_str());
}
