#include <QCoreApplication>
#include <cstdio>
#include <string>
#include "loader/presets_loader.h"
#include "loader/file_fetcher.h"
using namespace agentic_cmake;
int main(int argc, char** argv) {
    QCoreApplication app{argc, argv};
    if (argc < 3) { std::puts("usage: t7 disk <root> | http <url>"); return 2; }
    std::string mode = argv[1];
    loader::FileReader reader = mode == "disk" ? loader::local_file_reader(argv[2])
                                               : loader::http_file_reader(argv[2]);
    int fetches = 0;
    loader::FileReader counting = [&](std::string_view p) { ++fetches; std::printf("  fetch %.*s\n", int(p.size()), p.data()); return reader(p); };
    auto r = loader::load_presets(counting);
    std::printf("fetches: %d\npresets_text: %s\n", fetches, r.presets_text ? "present" : "absent");
    for (auto kind : presets::AllPresetKinds) {
        for (const auto& s : r.of(kind))
            std::printf("%s: %s  [%s]\n", std::string{presets::kind_key(kind)}.c_str(), s.preset.name.c_str(), s.file.c_str());
    }
    for (const auto& w : r.warnings) std::printf("WARNING: %s\n", w.c_str());
    std::printf("warnings: %zu\n", r.warnings.size());
}
