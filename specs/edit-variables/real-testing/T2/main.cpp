#include <iostream>
#include "cmake/cmake_cache.h"
#include "cmake/configure_command.h"
#include "cmake/configure_runner.h"
#include "loader/project_loader.h"
using namespace agentic_cmake;
static void show(const char* label, const std::vector<cmake::CacheEntry>& cache) {
    for (const auto& e : cache)
        if (e.name == "FOO" || e.name == "BAR") std::cout << label << " " << e.name << ":" << e.type << "=[" << e.value << "]\n";
}
int main(int argc, char** argv) {
    std::filesystem::path source = argv[1], build = argv[2];
    auto before = cmake::read_cmake_cache(build / "CMakeCache.txt");
    if (!before) { std::cout << "read error: " << before.error() << "\n"; return 1; }
    show("before", *before);
    std::vector<cmake::CacheEntry> changes{{.name = "FOO", .type = "BOOL", .value = "ON"},
                                           {.name = "BAR", .type = "STRING", .value = "a b"}};
    auto cmd = cmake::configure_command_for_build(build, *before, changes);
    std::cout << "command program=[" << cmd.program << "]\n";
    for (const auto& a : cmd.arguments) std::cout << "  arg=[" << a << "]\n";
    auto none = cmake::configure_command_for_build(build, *before);
    std::cout << "no-change program=[" << none.program << "]\n";
    for (const auto& a : none.arguments) std::cout << "  arg=[" << a << "]\n";
    auto empty = cmake::configure_command_for_build(build, *before, {});
    std::cout << "empty-changes args=" << empty.arguments.size() << "\n";
    cmake::ConfigureCommand received;
    auto recording = [&](const cmake::ConfigureCommand& c) { received = c; return cmake::run_configure(c); };
    auto loaded = loader::load_project(source, build, changes, recording);
    std::cout << "runner received program=[" << received.program << "]\n";
    for (const auto& a : received.arguments) std::cout << "  arg=[" << a << "]\n";
    if (!loaded) { std::cout << "load error: " << loaded.error() << "\n"; return 2; }
    std::cout << "loaded build_folder=" << loaded->build_folder << " targets=" << loaded->project.targets().size() << "\n";
    show("loaded", loaded->cache);
    // also with the default real runner directly
    std::vector<cmake::CacheEntry> back{{.name = "FOO", .type = "BOOL", .value = "OFF"}};
    auto again = loader::load_project(source, build, back);
    if (!again) { std::cout << "load2 error: " << again.error() << "\n"; return 3; }
    show("loaded2", again->cache);
    return 0;
}
