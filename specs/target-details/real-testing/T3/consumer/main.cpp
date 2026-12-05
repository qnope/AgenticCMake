#include <iostream>
#include "loader/project_loader.h"
#include "model/project.h"
#include "model/target_settings.h"
using namespace agentic_cmake;
static void print(const char* cat, const std::vector<model::SettingValue>& v) {
    std::cout << "    " << cat << " (" << v.size() << ")\n";
    for (const auto& s : v)
        std::cout << "      [" << s.value << "]" << (s.visibility == model::Visibility::None ? "" : " VIS!") << "\n";
}
int main(int argc, char** argv) {
    auto r = loader::load_project(argv[1], argc > 2 ? std::optional<std::filesystem::path>(argv[2]) : std::nullopt);
    if (!r) { std::cerr << "error: " << r.error() << "\n"; return 1; }
    for (const auto& t : r->project.targets()) {
        std::cout << "target " << t.name << (t.external ? " (external)" : "") << "\n";
        if (!t.effective) { std::cout << "    effective: NONE\n"; continue; }
        const auto& e = *t.effective;
        print("links", e.links); print("compile_features", e.compile_features);
        print("compile_definitions", e.compile_definitions); print("include_directories", e.include_directories);
        print("compile_options", e.compile_options); print("sources", e.sources);
    }
}
