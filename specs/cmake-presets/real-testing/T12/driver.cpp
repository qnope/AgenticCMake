#include <cstdio>
#include <iostream>
#include "cmake/configure_command.h"
#include "cmake/configure_runner.h"
#include "loader/file_fetcher.h"
#include "loader/presets_loader.h"
#include "loader/project_loader.h"

using namespace agentic_cmake;

int main(int argc, char** argv) {
    if (argc < 3) { std::cerr << "usage: driver <source> <preset>\n"; return 2; }
    const std::filesystem::path source = argv[1];
    std::cout << "current folder: " << std::filesystem::current_path() << "\n";
    const auto presets = loader::load_presets(loader::local_file_reader(source));
    for (const auto& w : presets.warnings) std::cout << "presets warning: " << w << "\n";
    int calls = 0;
    const loader::ConfigureRunner logging_runner = [&](const cmake::ConfigureCommand& command) {
        ++calls;
        std::cout << "runner call: " << command.program;
        for (const auto& a : command.arguments) std::cout << " " << a;
        std::cout << "  [in " << (command.working_folder ? command.working_folder->string() : "<current>") << "]\n";
        return cmake::run_configure(command);
    };
    const auto result = loader::load_project(source, presets.of(presets::PresetKind::Configure), argv[2],
                                             logging_runner, loader::current_preset_host());
    std::cout << "runner calls: " << calls << "\n";
    if (!result) { std::cout << "ERROR: " << result.error() << "\n"; return 1; }
    std::cout << "build folder: " << result->build_folder << "\n";
    for (const auto& t : result->project.targets()) {
        if (t.external) continue;
        std::cout << "target: " << t.name << " type=" << static_cast<int>(t.type) << " deps=";
        for (const auto& d : t.dependencies) std::cout << d << ",";
        std::cout << " defined in " << t.definition_file << ":" << t.definition_line << "\n";
    }
    std::cout << "cache entries: " << result->cache.size() << "\n";
    for (const auto& e : result->cache)
        if (e.name == "CMAKE_COMMAND" || e.name == "MY_FLAG" || e.name == "CMAKE_BUILD_TYPE" ||
            e.name == "CMAKE_GENERATOR" || e.name == "CMAKE_HOME_DIRECTORY" || e.name == "CMAKE_CACHEFILE_DIR")
            std::cout << "cache: " << e.name << ":" << e.type << "=" << e.value << "\n";
    return 0;
}
