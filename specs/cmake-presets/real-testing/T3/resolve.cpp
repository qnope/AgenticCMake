// Usage: resolve <CMakePresets.json> <kind 0..4> <preset name>
#include "presets/preset_inheritance.h"
#include "presets/presets_file.h"
#include <fstream>
#include <iostream>
#include <sstream>
using namespace agentic_cmake::presets;
static void dump(const char* title, const ResolvedValues& v) {
    std::cout << title << ":\n";
    for (const auto& r : v.values) std::cout << "  " << r.key << " = " << r.value.dump() << "   [from " << r.origin << "]\n";
}
int main(int argc, char** argv) {
    if (argc != 4) { std::cerr << "usage\n"; return 2; }
    std::ifstream in(argv[1]); std::stringstream ss; ss << in.rdbuf();
    auto file = read_presets_file(ss.str());
    if (!file) { std::cout << "read error: " << file.error() << "\n"; return 1; }
    auto kind = static_cast<PresetKind>(std::stoi(argv[2]));
    auto r = resolve_preset(file->of(kind), argv[3]);
    if (!r) { std::cout << "ERROR: " << r.error() << "\n"; return 1; }
    dump("fields", r->fields); dump("environment", r->environment); dump("cacheVariables", r->cache_variables);
    return 0;
}
