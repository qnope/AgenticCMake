// Loads a project through the public loader API and prints each target's definition.
#include <iostream>
#include <QCoreApplication>
#include "loader/project_loader.h"
#include "loader/file_api_reply.h"
int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    using namespace agentic_cmake;
    if (argc == 3 && std::string(argv[1]) == "--reply") {
        auto p = loader::read_file_api_reply(argv[2]);
        if (!p) { std::cout << "ERROR " << p.error() << "\n"; return 1; }
        for (const auto& t : p->targets())
            std::cout << t.name << " dir=" << p->directories().at(t.directory).source_path << " -> " << t.definition_file << ":" << t.definition_line << "\n";
        return 0;
    }
    auto loaded = loader::load_project(argv[1], std::nullopt);
    if (!loaded) { std::cout << "ERROR " << loaded.error() << "\n"; return 1; }
    const auto& p = loaded->project;
    for (const auto& t : p.targets())
        std::cout << t.name << " dir=" << p.directories().at(t.directory).source_path << " -> " << t.definition_file << ":" << t.definition_line << "\n";
}
