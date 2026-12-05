#pragma once

#include <nlohmann/json_fwd.hpp>

// The types of presets/, declared without their definitions. It uses no Qt class.
namespace agentic_cmake::presets {

using Json = nlohmann::ordered_json;

enum class PresetKind;
struct Preset;
struct PresetsFile;

} // namespace agentic_cmake::presets
