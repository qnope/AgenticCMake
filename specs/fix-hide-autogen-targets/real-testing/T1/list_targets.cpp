// Loads a project like the app does (configured mode, then read-only mode) and lists targets and dependencies.
#include <QCoreApplication>
#include <iostream>
#include "loader/project_loader.h"
#include "loader/static_reader.h"
#include "loader/file_fetcher.h"

using namespace agentic_cmake;

static const char* type_name(model::TargetType t) {
    switch (t) {
    case model::TargetType::Executable: return "EXECUTABLE";
    case model::TargetType::StaticLibrary: return "STATIC_LIBRARY";
    case model::TargetType::SharedLibrary: return "SHARED_LIBRARY";
    case model::TargetType::ModuleLibrary: return "MODULE_LIBRARY";
    case model::TargetType::ObjectLibrary: return "OBJECT_LIBRARY";
    case model::TargetType::InterfaceLibrary: return "INTERFACE_LIBRARY";
    case model::TargetType::Utility: return "UTILITY";
    }
    return "?";
}

static void dump(const model::Project& p, bool only_internal) {
    std::cout << "directories:\n";
    for (const auto& d : p.directories()) {
        if (only_internal && d.external) continue;
        std::cout << "  [" << d.source_path << "]" << (d.external ? " (external)" : "") << " targets:";
        for (const auto& t : d.targets) std::cout << " " << t;
        std::cout << "\n";
    }
    std::cout << "targets (" << p.targets().size() << "):\n";
    for (const auto& t : p.targets()) {
        if (only_internal && t.external) continue;
        std::cout << "  " << t.name << " " << type_name(t.type) << (t.external ? " external" : "")
                  << " def=" << t.definition_file << ":" << t.definition_line << " deps:";
        for (const auto& d : t.dependencies) std::cout << " " << d;
        std::cout << "\n";
    }
}

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    if (argc < 3) { std::cerr << "usage: list_targets configured|readonly <source> [build]\n"; return 2; }
    std::string mode = argv[1];
    bool only_internal = argc > 4;
    if (mode == "configured") {
        auto loaded = loader::load_project(argv[2], argc > 3 ? std::optional<std::filesystem::path>{argv[3]} : std::nullopt);
        if (!loaded) { std::cerr << "ERROR: " << loaded.error() << "\n"; return 1; }
        std::cout << "build folder: " << loaded->build_folder << "\n";
        dump(loaded->project, only_internal);
    } else {
        auto loaded = loader::read_project_statically(loader::local_file_reader(argv[2]));
        if (!loaded) { std::cerr << "ERROR: " << loaded.error() << "\n"; return 1; }
        dump(loaded->project, only_internal);
        std::cout << "missing files: " << loaded->missing_files.size() << "\n";
    }
    return 0;
}
