#pragma once

#include <nlohmann/json_fwd.hpp>

// The types of presets/, declared without their definitions. It uses no Qt class.
namespace agentic_cmake::presets {

using Json = nlohmann::ordered_json;

enum class PresetKind;
enum class ConditionType;
struct Preset;
struct PresetsFile;
struct ConditionForm;
struct MacroContext;
struct MacroHost;
struct PresetRunCommand;

} // namespace agentic_cmake::presets
