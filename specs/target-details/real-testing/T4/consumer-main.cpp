#include <cstdio>
#include <cstring>
#include <string>
#include "loader/cmake_project_source.h"
#include "loader/static_reader.h"
#include "loader/file_fetcher.h"
using namespace agentic_cmake;
using namespace agentic_cmake::model;
static const char* vis(Visibility v) {
    switch (v) { case Visibility::None: return "-"; case Visibility::Public: return "PUBLIC";
    case Visibility::Private: return "PRIVATE"; case Visibility::Interface: return "INTERFACE"; }
    return "?";
}
static void cat(const char* n, const std::vector<SettingValue>& v) {
    if (v.empty()) return;
    std::printf("      %s:\n", n);
    for (const auto& s : v) std::printf("        [%s] %s\n", vis(s.visibility), s.value.c_str());
}
static void settings(const TargetSettings& s) {
    cat("links", s.links); cat("compile_features", s.compile_features);
    cat("compile_definitions", s.compile_definitions); cat("include_directories", s.include_directories);
    cat("compile_options", s.compile_options); cat("sources", s.sources);
}
int main(int argc, char** argv) {
    if (argc < 3) { std::printf("usage: t4_user normal|readonly <src> [build]\n"); return 2; }
    std::expected<loader::SourcedProject, std::string> r;
    if (std::strcmp(argv[1], "normal") == 0) {
        std::optional<std::filesystem::path> build;
        if (argc > 3) build = argv[3];
        loader::CMakeProjectSource src{argv[2], build, {}};
        r = src.load();
    } else {
        loader::StaticProjectSource src{loader::local_file_reader(argv[2])};
        r = src.load();
    }
    if (!r) { std::printf("ERROR: %s\n", r.error().c_str()); return 1; }
    std::printf("mode=%s read_only=%d build=%s\n", argv[1], r->read_only,
                r->build_folder ? r->build_folder->string().c_str() : "(none)");
    for (const auto& m : r->missing_files) std::printf("missing: %s (%s)\n", m.path.c_str(), m.error.c_str());
    std::printf("aliases (%zu):\n", r->project.aliases().size());
    for (const auto& [a, t] : r->project.aliases()) std::printf("  %s -> %s\n", a.c_str(), t.c_str());
    for (const auto& t : r->project.targets()) {
        std::printf("target %s (%s:%d)%s%s\n", t.name.c_str(), t.definition_file.c_str(), t.definition_line,
                    t.external ? " external" : "", t.conditional ? " conditional" : "");
        std::printf("    declared:%s\n", t.declared == TargetSettings{} ? " (empty)" : "");
        settings(t.declared);
        if (t.effective) { std::printf("    effective:\n"); settings(*t.effective); }
        else std::printf("    effective: NONE\n");
    }
}
