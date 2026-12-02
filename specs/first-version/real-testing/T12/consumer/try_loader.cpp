#include <cstdio>
#include <filesystem>
#include <optional>
#include <string>
import agentic_cmake.model.project_loader;
import agentic_cmake.cmake.file_api_query;
int main(int argc, char** argv) {
    using namespace agentic_cmake;
    std::optional<std::filesystem::path> build;
    if (argc > 2) build = argv[2];
    if (std::string(argv[1]) == "query") { auto r = cmake::write_file_api_query(argv[2]); std::printf("query %s\n", r ? "ok" : r.error().c_str()); return !r; }
    auto r = model::load_project(argv[1], build);
    if (!r) { std::printf("ERROR:\n%s\n", r.error().c_str()); return 1; }
    std::printf("build folder: %s\n", r->build_folder.c_str());
    for (auto& d : r->project.directories()) { std::printf("dir %s targets:", d.source_path.c_str()); for (auto& t : d.targets) std::printf(" %s", t.c_str()); std::printf("\n"); }
    for (auto& t : r->project.targets()) { std::printf("target %s def=%s deps:", t.name.c_str(), t.definition_file.c_str()); for (auto& x : t.dependencies) std::printf(" %s", x.c_str()); std::printf("\n"); }
    std::printf("cache entries: %zu\n", r->cache.size());
    for (auto& c : r->cache) if (c.name == "CMAKE_HOME_DIRECTORY" || c.name == "CMAKE_BUILD_TYPE" || c.type == "INTERNAL") std::printf("  %s:%s=%s\n", c.name.c_str(), c.type.c_str(), c.value.c_str());
}
