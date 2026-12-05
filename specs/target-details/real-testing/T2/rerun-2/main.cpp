#include "loader/static_reader.h"
#include "loader/file_fetcher.h"
#include <cstdio>
#include <string>
using namespace agentic_cmake;
using namespace agentic_cmake::model;
static const char* vis(Visibility v) {
    switch (v) { case Visibility::None: return "-"; case Visibility::Public: return "PUBLIC";
    case Visibility::Private: return "PRIVATE"; case Visibility::Interface: return "INTERFACE"; }
    return "?";
}
static void cat(const char* n, const std::vector<SettingValue>& v) {
    if (v.empty()) return;
    std::printf("    %s:\n", n);
    for (const auto& s : v) std::printf("      [%s] %s\n", vis(s.visibility), s.value.c_str());
}
int main(int argc, char** argv) {
    if (argc < 2) { std::printf("usage: t2_user <root> [target...]\n"); return 2; }
    loader::StaticProjectSource src{loader::local_file_reader(argv[1])};
    auto r = src.load();
    if (!r) { std::printf("ERROR: %s\n", r.error().c_str()); return 1; }
    for (const auto& m : r->missing_files) std::printf("missing: %s (%s)\n", m.path.c_str(), m.error.c_str());
    for (const auto& t : r->project.targets()) {
        bool want = argc == 2;
        for (int i = 2; i < argc; ++i) want |= t.name == argv[i];
        if (!want) continue;
        std::printf("target %s  (%s:%d)%s%s deps:", t.name.c_str(), t.definition_file.c_str(), t.definition_line,
                    t.external ? " external" : "", t.conditional ? " conditional" : "");
        for (const auto& d : t.dependencies) std::printf(" %s", d.c_str());
        std::printf("\n");
        const auto& s = t.declared;
        cat("links", s.links); cat("compile_features", s.compile_features);
        cat("compile_definitions", s.compile_definitions); cat("include_directories", s.include_directories);
        cat("compile_options", s.compile_options); cat("sources", s.sources);
    }
}
