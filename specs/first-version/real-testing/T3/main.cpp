#include <cstdio>
#include <string>
#include <utility>
#include <vector>
import agentic_cmake.model.project;
import agentic_cmake.model.graph_layout;
using namespace agentic_cmake::model;
static void show(const char* title, std::vector<std::pair<std::string, std::vector<std::string>>> edges) {
    std::vector<Target> ts;
    for (auto& [n, d] : edges) ts.push_back(Target{.name = n, .dependencies = d});
    Project p{{Directory{.source_path = "."}}, std::move(ts)};
    std::printf("== %s\n", title);
    for (auto& n : layout_graph(p)) std::printf("  %-6s row=%d col=%d\n", n.name.c_str(), n.row, n.column);
}
int main() {
    show("A1", {{"app", {"core", "util"}}, {"core", {"util"}}, {"tool", {"util"}}, {"util", {}}});
    show("B15 chain+unknown dep", {{"x", {"y", "zlib"}}, {"y", {"z"}}, {"z", {}}, {"w", {}}});
    show("B16 cycle", {{"a", {"b"}}, {"b", {"a"}}});
    show("B16 self", {{"s", {"s"}}});
    show("B16 3-cycle + dependent", {{"top", {"p"}}, {"p", {"q"}}, {"q", {"r"}}, {"r", {"p"}}});
}
