#include "model/project.h"
#include <cstdio>
using namespace agentic_cmake::model;
static int failures = 0;
static void check(bool ok, const char* what) { std::printf("%s: %s\n", ok ? "OK  " : "FAIL", what); if (!ok) ++failures; }
int main() {
    const Project p{
        {Directory{.source_path = "."}, Directory{.source_path = "build/_deps/fmt-src", .parent = 0, .external = true}},
        {Target{.name = "app", .type = TargetType::Executable, .dependencies = {"zlib", "fmt"}},
         Target{.name = "zlib", .type = TargetType::Utility, .external = true},
         Target{.name = "fmt", .type = TargetType::StaticLibrary, .directory = 1, .external = true}}};
    check(p.targets().size() == 3, "3 targets");
    check(!p.targets()[0].external, "targets()[0] app not external");
    check(p.targets()[1].external, "targets()[1] zlib external");
    check(p.targets()[2].external, "targets()[2] fmt external");
    check(p.find_target("zlib") && p.find_target("zlib")->external, "find_target(zlib)->external");
    check(p.find_target("fmt") && p.find_target("fmt")->external, "find_target(fmt)->external");
    check(p.find_target("app") && !p.find_target("app")->external, "find_target(app) not external");
    check(!p.directories()[0].external, "directories()[0] not external");
    check(p.directories()[1].external, "directories()[1] external");
    check(!Target{}.external && !Directory{}.external && !Project{}.find_target("x"), "defaults not external");
    const Project copy = p;  // value semantics keep the flag
    check(copy.find_target("zlib")->external, "copy keeps external");
    std::printf("failures: %d\n", failures);
    return failures;
}
