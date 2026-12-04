#include <iostream>
#include "model/project.h"
using namespace agentic_cmake::model;
int main() {
    Target plain{.name = "app", .type = TargetType::Executable};
    Target cond{.name = "win_only", .type = TargetType::StaticLibrary, .conditional = true};
    std::cout << "default Target{}.conditional = " << Target{}.conditional << "\n";
    std::cout << "plain.conditional = " << plain.conditional << ", cond.conditional = " << cond.conditional << "\n";
    Project p({Directory{.source_path = "/src", .targets = {"app", "win_only"}}}, {plain, cond});
    for (const auto& t : p.targets()) std::cout << "targets(): " << t.name << " conditional=" << t.conditional << "\n";
    auto a = p.find_target("app"); auto w = p.find_target("win_only"); auto n = p.find_target("nope");
    std::cout << "find_target(app): " << (a ? (a->conditional ? "conditional" : "not conditional") : "missing") << "\n";
    std::cout << "find_target(win_only): " << (w ? (w->conditional ? "conditional" : "not conditional") : "missing") << "\n";
    std::cout << "find_target(nope): " << (n ? "found" : "nullopt") << "\n";
    Project copy = p;
    std::cout << "copy find_target(win_only): " << (copy.find_target("win_only")->conditional ? "conditional" : "not conditional") << "\n";
    bool ok = !Target{}.conditional && !a->conditional && w->conditional && !n && p.targets()[1].conditional && !p.targets()[0].conditional;
    std::cout << (ok ? "ALL OK" : "MISMATCH") << "\n";
    return ok ? 0 : 1;
}
