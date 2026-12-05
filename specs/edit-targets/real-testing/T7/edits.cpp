// Loads a real project with the static reader, builds a PendingProject, applies the edits of B10, B14 and A1
// through the public interface of model/project_edits.h and prints each result.
#include <QCoreApplication>
#include <iostream>
#include <string>
#include <vector>

#include "loader/file_fetcher.h"
#include "loader/static_reader.h"
#include "model/project_edits.h"

using namespace agentic_cmake;
using model::SettingCategory;
using model::Visibility;

static const char* vis(Visibility v) {
    switch (v) {
    case Visibility::None: return "-";
    case Visibility::Public: return "PUBLIC";
    case Visibility::Private: return "PRIVATE";
    case Visibility::Interface: return "INTERFACE";
    }
    return "?";
}
static void print_values(const char* cat, const std::vector<model::SettingValue>& values) {
    for (std::size_t i = 0; i < values.size(); ++i)
        std::cout << "      " << cat << "[" << i << "] " << values[i].value << " " << vis(values[i].visibility)
                  << (values[i].call.lock != model::CallLock::None ? " LOCKED" : "") << "\n";
}
static void dump(const model::PendingProject& p) {
    for (const auto& t : p.project.targets()) {
        std::cout << "    target " << t.name << " external=" << t.external << "\n";
        print_values("source", t.declared.sources);
        print_values("include", t.declared.include_directories);
        print_values("definition", t.declared.compile_definitions);
        print_values("option", t.declared.compile_options);
        print_values("feature", t.declared.compile_features);
        print_values("link", t.declared.links);
    }
    std::cout << "    changed:";
    for (const auto& c : p.changed_targets) std::cout << " " << c;
    std::cout << "\n    packages:";
    for (const auto& k : p.packages) std::cout << " {" << k.port << "," << k.find_package_name << "," << k.imported_target << "}";
    std::cout << "\n    to create:";
    for (const auto& s : p.sources_to_create) std::cout << " " << s;
    std::cout << "\n";
}
static bool same(const model::PendingProject& a, const model::PendingProject& b) {
    if (a.packages != b.packages || a.changed_targets != b.changed_targets || a.sources_to_create != b.sources_to_create) return false;
    if (a.project.targets().size() != b.project.targets().size()) return false;
    for (std::size_t i = 0; i < a.project.targets().size(); ++i) {
        const auto& x = a.project.targets()[i];
        const auto& y = b.project.targets()[i];
        if (x.name != y.name || !(x.declared == y.declared)) return false;
        // operator== on SettingValue ignores call; compare locks too
        auto locks = [](const model::TargetSettings& s) { std::vector<int> l; for (auto* v : {&s.sources,&s.links,&s.compile_definitions,&s.include_directories,&s.compile_options,&s.compile_features}) for (auto& e : *v) l.push_back(int(e.call.lock)); return l; };
        if (locks(x.declared) != locks(y.declared)) return false;
    }
    return true;
}
static model::PendingProject current;
static void step(const std::string& title, const model::EditResult& r, bool keep = true) {
    std::cout << "== " << title << "\n";
    if (!r) { std::cout << "  REFUSED: " << r.error() << "\n"; return; }
    std::cout << "  OK, unchanged vs input: " << (same(*r, current) ? "yes" : "no") << "\n";
    dump(*r);
    if (keep) current = *r;
}

int main(int argc, char** argv) {
    QCoreApplication qapp(argc, argv);
    const auto read = loader::read_project_statically(loader::local_file_reader(argv[1]));
    if (!read) { std::cout << "error: " << read.error() << "\n"; return 1; }
    current = model::PendingProject{.source_folder = argv[1], .project = read->project};
    std::cout << "== loaded\n"; dump(current);
    const auto base = current;

    std::cout << "\n##### A1 #####\n";
    step("A1.1 link_package app fmt PUBLIC", model::link_package(current, "app", {.port = "fmt", .find_package_name = "fmt", .imported_target = "fmt::fmt"}, Visibility::Public));
    // find index of core link
    auto app = current.project.find_target("app");
    std::size_t core_i = 0, def_i = 0;
    for (std::size_t i = 0; i < app->declared.links.size(); ++i) if (app->declared.links[i].value == "core") core_i = i;
    for (std::size_t i = 0; i < app->declared.compile_definitions.size(); ++i) if (app->declared.compile_definitions[i].call.lock != model::CallLock::None) def_i = i;
    step("A1.2 change_visibility app link core -> PUBLIC", model::change_visibility(current, "app", SettingCategory::Links, core_i, Visibility::Public));
    auto before = current;
    auto r = model::remove_value(current, "app", SettingCategory::CompileDefinitions, def_i);
    step("A1.3 remove locked definition", r);
    std::cout << "  current pending still identical: " << (same(current, before) ? "yes" : "no") << "\n";

    std::cout << "\n##### B10 #####\n";
    current = base;
    step("add option -Wall PRIVATE to app", model::add_value(current, "app", SettingCategory::CompileOptions, "-Wall", Visibility::Private));
    step("add option -Wall PRIVATE again (same visibility)", model::add_value(current, "app", SettingCategory::CompileOptions, "-Wall", Visibility::Private));
    step("add option -Wall PUBLIC (other visibility)", model::add_value(current, "app", SettingCategory::CompileOptions, "-Wall", Visibility::Public), false);
    step("change_value option[0] -> -Wextra", model::change_value(current, "app", SettingCategory::CompileOptions, 0, "-Wextra"));
    step("change_visibility option[0] -> INTERFACE", model::change_visibility(current, "app", SettingCategory::CompileOptions, 0, Visibility::Interface));
    step("remove_value option[0]", model::remove_value(current, "app", SettingCategory::CompileOptions, 0));
    step("remove file-declared include[0] of app", model::remove_value(current, "app", SettingCategory::IncludeDirectories, 0));
    step("change_value file-declared link core -> core2", model::change_value(current, "app", SettingCategory::Links, 0, "core2"));
    step("remove definition APP_PLAIN=1 (index 1, same locked call as ${DEFS})", model::remove_value(current, "app", SettingCategory::CompileDefinitions, 1));
    before = current;
    step("change_value locked definition", model::change_value(current, "app", SettingCategory::CompileDefinitions, 0, "X"));
    step("change_visibility locked definition", model::change_visibility(current, "app", SettingCategory::CompileDefinitions, 0, Visibility::Public));
    step("edit external Threads::Threads add_value", model::add_value(current, "Threads::Threads", SettingCategory::CompileOptions, "-O2", Visibility::Private));
    step("iface add include PUBLIC", model::add_value(current, "iface", SettingCategory::IncludeDirectories, "x", Visibility::Public));
    step("iface add include PRIVATE", model::add_value(current, "iface", SettingCategory::IncludeDirectories, "x", Visibility::Private));
    step("iface change_visibility include[0] -> PUBLIC", model::change_visibility(current, "iface", SettingCategory::IncludeDirectories, 0, Visibility::Public));
    std::cout << "  current pending still identical after refusals: " << (same(current, before) ? "yes" : "no") << "\n";
    step("iface add include INTERFACE", model::add_value(current, "iface", SettingCategory::IncludeDirectories, "more", Visibility::Interface));
    step("index out of range", model::remove_value(current, "app", SettingCategory::CompileOptions, 99));
    step("unknown target", model::add_value(current, "nope", SettingCategory::CompileOptions, "-x", Visibility::Private));

    std::cout << "\n##### B14 #####\n";
    current = base;
    step("add_source existing.cpp to app", model::add_source(current, "app", "existing.cpp"));
    step("add_source new/missing.cpp to app", model::add_source(current, "app", "new/missing.cpp"));
    step("add_source new/missing.cpp again", model::add_source(current, "app", "new/missing.cpp"));
    step("add_source ../core.cpp (exists)", model::add_source(current, "app", "../core.cpp"));
    step("add_source to iface (interface library)", model::add_source(current, "iface", "foo.cpp"));
    step("link_package nlohmann-json PRIVATE to core", model::link_package(current, "core", {.port = "nlohmann-json", .find_package_name = "nlohmann_json", .imported_target = "nlohmann_json::nlohmann_json"}, Visibility::Private));
    step("link_package fmt INTERFACE to iface", model::link_package(current, "iface", {.port = "fmt", .find_package_name = "fmt", .imported_target = "fmt::fmt"}, Visibility::Interface));
    step("link_package fmt PUBLIC to app (port already recorded)", model::link_package(current, "app", {.port = "fmt", .find_package_name = "fmt", .imported_target = "fmt::fmt"}, Visibility::Public));
    step("link_package fmt PRIVATE to iface (refused)", model::link_package(current, "iface", {.port = "fmt", .find_package_name = "fmt", .imported_target = "fmt::fmt"}, Visibility::Private));
    return 0;
}
