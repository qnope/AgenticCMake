// Real-test program for T4: uses the public interface of cmake/target_rewrite.h.
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include "cmake/target_rewrite.h"

namespace ac = agentic_cmake::cmake;

static std::string read(const std::string& p) { std::ifstream f(p, std::ios::binary); std::stringstream s; s << f.rdbuf(); return s.str(); }
static void write(const std::string& p, const std::string& t) { std::filesystem::create_directories(std::filesystem::path(p).parent_path()); std::ofstream f(p, std::ios::binary); f << t; }

int main(int argc, char** argv) {
    std::string mode = argv[1];
    if (mode == "rewrite") {  // rewrite <in> <out> <add_line> <call_lines comma> [calls...]
        ac::TargetCallLines l;
        l.add_line = std::stoi(argv[4]);
        std::string cl = argv[5];
        std::stringstream ss(cl); std::string x;
        while (std::getline(ss, x, ',')) if (!x.empty()) l.call_lines.push_back(std::stoi(x));
        std::vector<std::string> calls;
        for (int i = 6; i < argc; ++i) calls.emplace_back(argv[i]);
        write(argv[3], ac::rewrite_target(read(argv[2]), l, calls));
    } else if (mode == "append") {  // append <in> <out> [calls...]
        std::vector<std::string> calls;
        for (int i = 4; i < argc; ++i) calls.emplace_back(argv[i]);
        write(argv[3], ac::append_calls(read(argv[2]), calls));
    } else if (mode == "subdir") {  // subdir <in> <out> <name>
        write(argv[3], ac::append_subdirectory(read(argv[2]), argv[4]));
    }
    return 0;
}
