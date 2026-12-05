#include "model/project.h"
#include "model/target_settings.h"
#include <cstdio>
#include <string>
using namespace agentic_cmake::model;

static const char* vis(Visibility v) {
    switch (v) { case Visibility::None: return "None"; case Visibility::Public: return "PUBLIC";
    case Visibility::Private: return "PRIVATE"; case Visibility::Interface: return "INTERFACE"; }
    return "?";
}
static void dump_cat(const char* n, const std::vector<SettingValue>& v) {
    std::printf("    %s:", n);
    for (const auto& s : v) std::printf(" [%s|%s]", s.value.c_str(), vis(s.visibility));
    std::printf("\n");
}
static void dump(const char* title, const TargetSettings& s) {
    std::printf("  %s\n", title);
    dump_cat("links", s.links); dump_cat("compile_features", s.compile_features);
    dump_cat("compile_definitions", s.compile_definitions); dump_cat("include_directories", s.include_directories);
    dump_cat("compile_options", s.compile_options); dump_cat("sources", s.sources);
}
static void dump_target(const Target& t) {
    std::printf("target %s\n", t.name.c_str());
    dump("declared", t.declared);
    if (t.effective) dump("effective", *t.effective); else std::printf("  effective: <none>\n");
}
int main() {
    int fails = 0;
    auto check = [&](bool ok, const char* what) { std::printf("%s: %s\n", ok ? "OK  " : "FAIL", what); if (!ok) ++fails; };

    TargetSettings declared{
        .links = {{"core", Visibility::Public}, {"m", Visibility::Private}, {"z", Visibility::None}},
        .compile_features = {{"cxx_std_26", Visibility::Public}},
        .compile_definitions = {{"A=1", Visibility::Private}, {"B", Visibility::Private}, {"$<$<CONFIG:Debug>:DBG>", Visibility::Interface}},
        .include_directories = {{"inc", Visibility::Interface}},
        .compile_options = {{"-Wall", Visibility::Private}},
        .sources = {{"main.cpp", Visibility::Private}, {"a.cpp", Visibility::Private}, {"a.h", Visibility::Public}},
    };
    TargetSettings effective{
        .links = {{"core", Visibility::None}, {"m", Visibility::None}},
        .compile_features = {{"CXX 26", Visibility::None}},
        .compile_definitions = {{"A=1", Visibility::None}, {"B", Visibility::None}},
        .include_directories = {{"/src/inc", Visibility::None}},
        .compile_options = {{"-Wall", Visibility::None}, {"-g", Visibility::None}},
        .sources = {{"main.cpp", Visibility::None}, {"a.cpp", Visibility::None}},
    };
    Target app{.name = "app", .type = TargetType::Executable, .directory = 0, .dependencies = {"core"},
               .definition_file = "CMakeLists.txt", .definition_line = 3,
               .declared = declared, .effective = effective};
    Target core{.name = "core", .type = TargetType::StaticLibrary, .directory = 0};
    Target decl_only{.name = "declonly", .type = TargetType::InterfaceLibrary, .declared = {.links = {{"core", Visibility::Interface}}}};
    Target eff_empty{.name = "effempty", .type = TargetType::Utility, .effective = TargetSettings{}};

    Project project({Directory{.source_path = "/src", .targets = {"app", "core", "declonly", "effempty"}}},
                    {app, core, decl_only, eff_empty});

    for (const auto& t : project.targets()) dump_target(t);

    const auto& ts = project.targets();
    check(ts.size() == 4, "4 targets in targets()");
    check(ts[0].declared == declared, "app declared via targets() same order/visibility");
    check(ts[0].effective && *ts[0].effective == effective, "app effective via targets()");
    auto f = project.find_target("app");
    check(f.has_value(), "find_target(app) found");
    check(f && f->declared == declared, "find_target(app) declared equal");
    check(f && f->effective.has_value() && *f->effective == effective, "find_target(app) effective equal");
    check(f && f->declared.links[0].value == "core" && f->declared.links[0].visibility == Visibility::Public, "first link core PUBLIC");
    check(f && f->declared.links[2].visibility == Visibility::None, "link without keyword has None");
    check(f && f->dependencies == std::vector<std::string>{"core"} && f->definition_line == 3, "other fields kept");
    auto c = project.find_target("core");
    check(c && c->declared == TargetSettings{} && !c->effective.has_value(), "core: empty declared, no effective");
    check(c && c->declared.links.empty() && c->declared.sources.empty(), "core declared categories empty");
    auto d = project.find_target("declonly");
    check(d && d->declared.links.size() == 1 && !d->effective, "declonly: declared only, no effective");
    auto e = project.find_target("effempty");
    check(e && e->effective.has_value() && *e->effective == TargetSettings{}, "effempty: effective present but empty (distinct from none)");
    check(!project.find_target("nope").has_value(), "unknown target not found");
    Target def{};
    check(def.declared == TargetSettings{} && !def.effective, "default Target: empty declared, no effective");
    Project empty{};
    check(empty.targets().empty() && !empty.find_target("app"), "default Project: no targets");
    // copy/move of Project keeps settings
    Project copy = project;
    Project moved = std::move(copy);
    auto m = moved.find_target("app");
    check(m && m->declared == declared && *m->effective == effective, "copied+moved Project keeps settings");
    std::printf("%s (%d failures)\n", fails ? "FAILED" : "ALL OK", fails);
    return fails ? 1 : 0;
}
