#pragma once

#include "presets/fwd_decls.h"

#include <nlohmann/json.hpp>

#include <array>
#include <cstddef>
#include <expected>
#include <string>
#include <string_view>
#include <vector>

namespace agentic_cmake::presets {

// The kinds of presets, in the order of the file format.
enum class PresetKind { Configure, Build, Test, Package, Workflow };

inline constexpr std::size_t PresetKindCount = 5;

inline constexpr std::array<PresetKind, PresetKindCount> AllPresetKinds{
    PresetKind::Configure, PresetKind::Build, PresetKind::Test, PresetKind::Package, PresetKind::Workflow};

// The key of the array of the presets of `kind`, such as "configurePresets".
[[nodiscard]] std::string_view kind_key(PresetKind kind);

// One preset as the file writes it: its name, and its own fields (the whole
// JSON object of the preset, "name" included, nothing inherited).
struct Preset {
    std::string name;
    Json fields;
};

// The content of a CMakePresets.json: its version (0 when missing), its
// include list, and its presets per kind in the order of the file.
struct PresetsFile {
    int version = 0;
    std::vector<std::string> includes;
    std::array<std::vector<Preset>, PresetKindCount> presets;

    [[nodiscard]] const std::vector<Preset>& of(PresetKind kind) const;
};

// Reads the text of a CMakePresets.json. A text that is not valid JSON, whose
// root is not an object, whose kind is not an array or whose preset has no
// "name" gives a message that says why, without naming a file (it may be an
// included file: the caller names it). Never throws.
[[nodiscard]] std::expected<PresetsFile, std::string> read_presets_file(std::string_view text);

} // namespace agentic_cmake::presets
