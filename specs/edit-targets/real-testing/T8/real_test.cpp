#include <QCoreApplication>
#include <cstdio>
#include <filesystem>
#include <iostream>
#include "loader/file_fetcher.h"
#include "loader/static_reader.h"
#include "model/target_structure_edits.h"

using namespace agentic_cmake;
using namespace agentic_cmake::model;

static const char* vis(Visibility v) {
    switch (v) { case Visibility::None: return "-"; case Visibility::Public: return "PUBLIC";
        case Visibility::Private: return "PRIVATE"; case Visibility::Interface: return "INTERFACE"; }
    return "?";
}
static const char* lock(CallLock l) {
    switch (l) { case CallLock::None: return ""; case CallLock::Written: return " [locked:written]";
        case CallLock::Block: return " [locked:block]"; case CallLock::OtherFile: return " [locked:otherfile]"; }
    return "?";
}
static void cat(const char* n, const std::vector<SettingValue>& vs) {
    for (auto& v : vs) std::cout << "      " << n << " " << vis(v.visibility) << " " << v.value << lock(v.call.lock) << "\n";
}
static void dump(const PendingProject& p, const char* title) {
    std::cout << "=== " << title << "\n  directories:\n";
    for (std::size_t i = 0; i < p.project.directories().size(); ++i) {
        auto& d = p.project.directories()[i];
        std::cout << "    [" << i << "] '" << d.source_path << "' parent=" << (d.parent ? std::to_string(*d.parent) : "none") << " subdirs=";
        for (auto s : d.subdirectories) std::cout << s << ",";
        std::cout << " targets=";
        for (auto& t : d.targets) std::cout << t << ",";
        std::cout << "\n";
    }
    std::cout << "  targets:\n";
    for (auto& t : p.project.targets()) {
        std::cout << "    " << t.name << " type=" << static_cast<int>(t.type) << " dir=" << t.directory << " def=" << t.definition_file
                  << " editable=" << t.editable << " external=" << t.external << " deps=";
        for (auto& d : t.dependencies) std::cout << d << ",";
        std::cout << "\n";
        auto& s = t.declared;
        cat("src", s.sources); cat("inc", s.include_directories); cat("def", s.compile_definitions);
        cat("opt", s.compile_options); cat("feat", s.compile_features); cat("link", s.links);
    }
    std::cout << "  changed:";
    for (auto& c : p.changed_targets) std::cout << " " << c;
    std::cout << "\n";
}
static void show(const char* what, const EditResult& r) {
    std::cout << "--- " << what << ": " << (r ? std::string{"ACCEPTED"} : "REFUSED: " + r.error()) << "\n";
}
static std::vector<std::string> names(const PendingProject& p) {
    std::vector<std::string> n; for (auto& t : p.project.targets()) n.push_back(t.name); return n;
}

int main(int argc, char** argv) {
    QCoreApplication app{argc, argv};
    std::filesystem::path root = argv[1];
    auto read = loader::read_project_statically(loader::local_file_reader(root));
    if (!read) { std::cout << "load error: " << read.error() << "\n"; return 1; }
    PendingProject p0{.source_folder = root, .project = read->project};
    dump(p0, "loaded");

    std::cout << "\n##### A1\n";
    auto r1 = rename_target(p0, "core", "engine"); show("rename core->engine", r1); if (!r1) return 2;
    dump(*r1, "after rename");
    auto r2 = change_type(*r1, "engine", TargetType::InterfaceLibrary); show("engine -> INTERFACE", r2); if (!r2) return 2;
    dump(*r2, "after retype");
    std::size_t root_dir = 0;
    for (std::size_t i = 0; i < r2->project.directories().size(); ++i)
        if (r2->project.directories()[i].source_path == "." || r2->project.directories()[i].source_path.empty()) root_dir = i;
    std::cout << "root dir index " << root_dir << " path '" << r2->project.directories()[root_dir].source_path << "'\n";
    // tools/tool: create a "tools" subdir first? Use subdirectory "tools" then... spec: <directory>/<name>
    auto r3 = create_target(*r2, NewTarget{.name = "tool", .type = TargetType::Executable, .directory = root_dir, .subdirectory = "tools"});
    show("create tool in subdir 'tools' of root", r3); if (!r3) return 2;
    dump(*r3, "after create");
    auto r4 = delete_target(*r3, "tool"); show("delete tool", r4); if (!r4) return 2;
    dump(*r4, "after delete");
    std::cout << "targets equal to before create: " << (names(*r4) == names(*r2)) << "\n";
    bool same = r4->project.targets().size() == r2->project.targets().size();
    for (std::size_t i = 0; same && i < r2->project.targets().size(); ++i) {
        auto& a = r2->project.targets()[i]; auto& b = r4->project.targets()[i];
        same = a.name == b.name && a.type == b.type && a.directory == b.directory && a.declared == b.declared && a.dependencies == b.dependencies;
    }
    std::cout << "targets deeply equal to before create: " << same << "\n";

    std::cout << "\n##### B11 rename refusals and edge cases\n";
    show("rename core -> ''", rename_target(p0, "core", ""));
    show("rename core -> 'my core'", rename_target(p0, "core", "my core"));
    show("rename core -> 'co/re'", rename_target(p0, "core", "co/re"));
    show("rename core -> 'cöre'", rename_target(p0, "core", "c\xc3\xb6re"));
    show("rename core -> 'util' (in use)", rename_target(p0, "core", "util"));
    show("rename core -> 'core' (same name)", rename_target(p0, "core", "core"));
    show("rename core -> 'A_z.0+-'", rename_target(p0, "core", "A_z.0+-"));
    show("rename dyn (name with variable)", rename_target(p0, "dyn", "dyn2"));
    show("rename util (locked link in plug)", rename_target(p0, "util", "util2"));
    show("rename nosuch", rename_target(p0, "nosuch", "x"));

    std::cout << "\n##### B12 retype\n";
    auto t1 = change_type(p0, "core", TargetType::SharedLibrary); show("core -> SHARED", t1);
    if (t1) dump(*t1, "core shared");
    show("util -> INTERFACE (locked PRIVATE def)", change_type(p0, "util", TargetType::InterfaceLibrary));
    show("dyn -> SHARED (not editable)", change_type(p0, "dyn", TargetType::SharedLibrary));
    auto t2 = change_type(p0, "iface", TargetType::StaticLibrary); show("iface -> STATIC", t2);
    if (t2) dump(*t2, "iface static");

    std::cout << "\n##### B13 create/delete\n";
    std::size_t core_dir = p0.project.find_target("core")->directory, plug_dir = p0.project.find_target("plug")->directory;
    auto c1 = create_target(p0, NewTarget{.name = "newlib", .type = TargetType::StaticLibrary, .directory = core_dir}); show("create newlib in core dir", c1);
    if (c1) dump(*c1, "created in core dir");
    show("create '' ", create_target(p0, NewTarget{.name = "", .directory = core_dir}));
    show("create 'bad name'", create_target(p0, NewTarget{.name = "bad name", .directory = core_dir}));
    show("create 'app' (in use)", create_target(p0, NewTarget{.name = "app", .directory = core_dir}));
    show("create subdir ''", create_target(p0, NewTarget{.name = "x", .directory = core_dir, .subdirectory = ""}));
    show("create subdir 'a/b'", create_target(p0, NewTarget{.name = "x", .directory = core_dir, .subdirectory = "a/b"}));
    show("create subdir 'a\\b'", create_target(p0, NewTarget{.name = "x", .directory = core_dir, .subdirectory = "a\\b"}));
    show("create subdir 'existing' (empty dir on disk)", create_target(p0, NewTarget{.name = "x", .directory = plug_dir, .subdirectory = "existing"}));
    show("create subdir 'plug.cpp' (file on disk)", create_target(p0, NewTarget{.name = "x", .directory = plug_dir, .subdirectory = "plug.cpp"}));
    show("create subdir 'app' of root (project dir)", create_target(p0, NewTarget{.name = "x", .directory = root_dir, .subdirectory = "app"}));
    auto c2 = create_target(p0, NewTarget{.name = "x", .type = TargetType::InterfaceLibrary, .directory = core_dir, .subdirectory = "x"}); show("create x in core/x", c2);
    if (c2) dump(*c2, "created in core/x");

    auto d1 = delete_target(p0, "core"); show("delete core", d1);
    if (d1) dump(*d1, "core deleted");
    show("delete util (locked link)", delete_target(p0, "util"));
    show("delete dyn (not editable)", delete_target(p0, "dyn"));
    std::cout << "source project unchanged after all edits: " << (names(p0) == names(PendingProject{.project = read->project})) << "\n";
    return 0;
}
