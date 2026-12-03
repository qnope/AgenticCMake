#include <iostream>
#include "model/external_filter.h"
#include "model/project.h"
using namespace agentic_cmake::model;
static int failures = 0;
static void print(const char* title, const Project& p) {
    std::cout << "== " << title << "\n";
    for (auto& d : p.directories()) {
        std::cout << "  dir " << d.source_path << " parent=" << (d.parent ? std::to_string(*d.parent) : "-") << " subs=[";
        for (auto s : d.subdirectories) std::cout << s << " ";
        std::cout << "] targets=[";
        for (auto& t : d.targets) std::cout << t << " ";
        std::cout << "] external=" << d.external << "\n";
    }
    for (auto& t : p.targets()) {
        std::cout << "  target " << t.name << " dir=" << t.directory << " ext=" << t.external << " deps=[";
        for (auto& d : t.dependencies) std::cout << d << " ";
        std::cout << "] def=" << t.definition_file << ":" << t.definition_line << "\n";
    }
}
static void check(bool ok, const char* what) { std::cout << (ok ? "  OK   " : "  FAIL ") << what << "\n"; if (!ok) ++failures; }
using V = std::vector<std::string>;
int main() {
    { // A1
        Project p{{Directory{.source_path = "/src", .subdirectories = {1}, .targets = {"app", "zlib"}},
                   Directory{.source_path = "/src/lib", .parent = 0, .targets = {"lib"}}},
                  {Target{.name = "app", .type = TargetType::Executable, .dependencies = {"lib", "zlib"}, .definition_file = "CMakeLists.txt", .definition_line = 3},
                   Target{.name = "lib", .type = TargetType::StaticLibrary, .directory = 1},
                   Target{.name = "zlib", .type = TargetType::SharedLibrary, .external = true}}};
        print("A1 input", p); auto r = without_external_targets(p); print("A1 result", r);
        check(r.targets().size() == 2 && r.targets()[0].name == "app" && r.targets()[1].name == "lib", "targets are app, lib");
        check(r.targets()[0].dependencies == V{"lib"}, "app -> {lib}");
        check(r.directories().size() == 2 && r.directories()[0].targets == V{"app"} && r.directories()[1].targets == V{"lib"}, "no zlib in directories");
        check(r.directories()[1].parent == 0 && r.directories()[0].subdirectories == std::vector<std::size_t>{1}, "parents/subdirs kept");
        check(!r.find_target("zlib") && r.find_target("app")->definition_line == 3, "zlib not found, app info kept");
    }
    { // no external
        Project p{{Directory{.source_path = "/s", .targets = {"a", "b"}}},
                  {Target{.name = "a", .dependencies = {"b"}}, Target{.name = "b"}}};
        auto r = without_external_targets(p); print("no external result", r);
        check(r.targets().size() == 2 && r.targets()[0].dependencies == V{"b"} && r.directories()[0].targets == V{"a", "b"}, "unchanged");
    }
    { // external in an external directory + chain a->b->ext1->ext2, ext1 depends on ext2
        Project p{{Directory{.source_path = "/s", .subdirectories = {1}, .targets = {"a", "b"}},
                   Directory{.source_path = "/build/_deps/fmt-src", .parent = 0, .targets = {"fmt", "fmt_header"}, .external = true}},
                  {Target{.name = "a", .dependencies = {"b", "fmt"}}, Target{.name = "b", .dependencies = {"fmt_header", "pthread"}},
                   Target{.name = "fmt", .directory = 1, .dependencies = {"fmt_header"}, .external = true},
                   Target{.name = "fmt_header", .directory = 1, .external = true}}};
        auto r = without_external_targets(p); print("chain result", r);
        check(r.targets().size() == 2, "only a, b left");
        check(r.targets()[0].dependencies == V{"b"}, "a -> {b}");
        check(r.targets()[1].dependencies == V{"pthread"}, "b keeps non-target name 'pthread' (not a target in project)");
        check(r.directories().size() == 2 && r.directories()[1].targets.empty() && r.directories()[1].external, "external dir kept, emptied");
        check(r.directories()[1].parent == 0, "dir parent kept");
    }
    { // empty project
        auto r = without_external_targets(Project{}); check(r.targets().empty() && r.directories().empty(), "empty project -> empty");
    }
    std::cout << (failures ? "FAILURES: " : "ALL OK ") << failures << "\n";
    return failures != 0;
}
