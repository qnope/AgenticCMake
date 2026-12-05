#pragma once

#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "loader/file_fetcher.h"
#include "presets/presets_file.h"

namespace agentic_cmake::loader {

// The presets file of a project, at its root.
inline constexpr std::string_view PresetsFileName = "CMakePresets.json";

// A preset and the file it comes from, relative to the project root, such as "CMakePresets.json" or
// "presets/ci.json".
struct SourcedPreset {
    presets::Preset preset;
    std::string file;
};

// The presets of a project: those of CMakePresets.json, then those of each file it includes, per kind;
// the text of CMakePresets.json when it exists; and the warnings met while reading them.
struct LoadedPresets {
    std::optional<std::string> presets_text;
    std::array<std::vector<SourcedPreset>, presets::PresetKindCount> presets;
    std::vector<std::string> warnings;

    [[nodiscard]] const std::vector<SourcedPreset>& of(presets::PresetKind kind) const;
};

// Reads CMakePresets.json and the files it includes (each relative to the file that includes it, read
// recursively, each file once) through `read_file`: local_file_reader for a normal project, the fetcher
// of the project source in read-only mode. No CMakePresets.json gives no presets and no warning; a file
// that cannot be read or parsed gives a warning that names it, and its presets are left out; a name used
// twice in a kind gives a warning.
[[nodiscard]] LoadedPresets load_presets(const FileReader& read_file);

}  // namespace agentic_cmake::loader
