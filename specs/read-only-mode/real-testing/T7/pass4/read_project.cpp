// Real test of T7: reads a project with the static reader (local folder, URL, or built-in A1/A2 sample)
// through StaticProjectSource and prints what a user would see.
#include <QCoreApplication>
#include <iostream>
#include <map>
#include <string>
#include "loader/file_fetcher.h"
#include "loader/static_reader.h"

using namespace agentic_cmake;

static const char* type_name(model::TargetType t) {
    switch (t) {
    case model::TargetType::Executable: return "Executable";
    case model::TargetType::StaticLibrary: return "StaticLibrary";
    case model::TargetType::SharedLibrary: return "SharedLibrary";
    case model::TargetType::ModuleLibrary: return "ModuleLibrary";
    case model::TargetType::ObjectLibrary: return "ObjectLibrary";
    case model::TargetType::InterfaceLibrary: return "InterfaceLibrary";
    case model::TargetType::Utility: return "Utility";
    }
    return "?";
}

static loader::FileReader memory_reader(std::map<std::string, std::string, std::less<>> files) {
    return [files](std::string_view p) -> std::expected<std::string, std::string> {
        auto it = files.find(p);
        if (it == files.end()) return std::unexpected("no such file: " + std::string(p));
        return it->second;
    };
}

static const std::string A1_ROOT = R"(project(demo)
option(WITH_GUI "" ON)
add_subdirectory(core)
if(WITH_GUI)
  add_executable(app main.cpp)
endif()
target_link_libraries(app PRIVATE core Qt6::Widgets)
if(WIN32)
  add_library(win STATIC w.cpp)
endif()
)";

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    if (argc < 2) { std::cerr << "usage: read_project <dir|url|a1|a2|a2root>\n"; return 2; }
    std::string arg = argv[1];
    loader::FileReader reader;
    if (arg == "a1") reader = memory_reader({{"CMakeLists.txt", A1_ROOT}, {"core/CMakeLists.txt", "add_library(core)\n"}});
    else if (arg == "a2") reader = memory_reader({{"CMakeLists.txt", A1_ROOT + "add_subdirectory(gone)\n"}, {"core/CMakeLists.txt", "add_library(core)\n"}});
    else if (arg == "a2root") reader = memory_reader({});
    else if (arg.starts_with("http")) reader = loader::http_file_reader(arg);
    else reader = loader::local_file_reader(arg);

    loader::StaticProjectSource source{reader};
    const loader::ProjectSource& ps = source;
    auto r = ps.load();
    if (!r) { std::cout << "ERROR: " << r.error() << "\n"; return 1; }
    std::cout << "read_only=" << r->read_only << " build_folder=" << (r->build_folder ? r->build_folder->string() : "<none>") << "\n";
    std::cout << "== directories\n";
    const auto& dirs = r->project.directories();
    for (std::size_t i = 0; i < dirs.size(); ++i) {
        std::cout << i << " '" << dirs[i].source_path << "' parent=" << (dirs[i].parent ? std::to_string(*dirs[i].parent) : "-") << " targets:";
        for (auto& t : dirs[i].targets) std::cout << ' ' << t;
        std::cout << "\n";
    }
    std::cout << "== targets\n";
    for (auto& t : r->project.targets()) {
        std::cout << t.name << " [" << type_name(t.type) << "] dir=" << t.directory << " at " << t.definition_file << ':' << t.definition_line
                  << (t.external ? " EXTERNAL" : "") << (t.conditional ? " CONDITIONAL" : "") << " deps:";
        for (auto& d : t.dependencies) std::cout << ' ' << d;
        std::cout << "\n";
    }
    std::cout << "== variables\n";
    for (auto& v : r->variables) std::cout << v.name << " : " << v.type << " = '" << v.value << "' help='" << v.help << "'\n";
    std::cout << "== missing files\n";
    for (auto& m : r->missing_files) std::cout << m.path << " -> " << m.error << "\n";
    std::cout << "== texts\n";
    for (auto& [p, t] : r->texts) std::cout << p << " (" << t.size() << " bytes)\n";
    return 0;
}
