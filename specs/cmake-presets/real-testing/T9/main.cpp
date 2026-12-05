#include "presets/preset_macros.h"
#include "presets/presets_file.h"
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
using namespace agentic_cmake::presets;
static std::optional<std::string> penv(std::string_view n) {
    const char* v = std::getenv(std::string(n).c_str());
    if (!v) return std::nullopt;
    return std::string(v);
}
// usage: t9 <presets file> [preset...]   -> binaryDir of each (all configure presets if none)
//        t9 --expand <value> <sourceDir> <presetName> <generator>
int main(int argc, char** argv) {
    if (argc > 1 && std::string(argv[1]) == "--expand") {
        MacroContext c{.source_dir = argv[3], .file_dir = argv[3], .preset_name = argv[4], .generator = argv[5],
                       .host_system_name = "Linux", .environment = {}, .process_environment = penv};
        std::cout << expand_macros(argv[2], c) << "\n";
        return 0;
    }
    std::filesystem::path file = std::filesystem::absolute(argv[1]);
    std::ifstream in(file); std::stringstream ss; ss << in.rdbuf();
    auto presets = read_presets_file(ss.str());
    if (!presets) { std::cout << "read error: " << presets.error() << "\n"; return 1; }
    MacroHost host{.source_dir = file.parent_path().generic_string(), .file_dir = file.parent_path().generic_string(),
                   .host_system_name = "Linux", .process_environment = penv};
    const auto& cfg = presets->of(PresetKind::Configure);
    std::vector<std::string> names;
    for (int i = 2; i < argc; ++i) names.emplace_back(argv[i]);
    if (names.empty()) for (const auto& p : cfg) names.push_back(p.name);
    for (const auto& n : names) {
        auto r = resolve_binary_dir(cfg, n, host);
        std::cout << n << " -> " << (r ? *r : "ERROR: " + r.error()) << "\n";
    }
}
