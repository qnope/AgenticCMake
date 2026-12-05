#pragma once

// The text and the helpers shared by the tests of preset_references.h.

#include "presets/presets_file.h"

#include <nlohmann/json.hpp>

#include <string>
#include <string_view>
#include <vector>

namespace agentic_cmake::presets::fixtures {

// The configure preset "dev" is referenced by "inherits" (a string and a
// list), by a build, a test and a package preset, and by a workflow step.
inline const std::string DevFile = R"({
  "version": 6,
  "configurePresets": [
    {"name": "dev", "binaryDir": "${sourceDir}/build/dev"},
    {"name": "child", "inherits": "dev", "unknownField": 1},
    {"name": "both", "inherits": ["base", "dev"]},
    {"name": "base", "hidden": true}
  ],
  "buildPresets": [
    {"name": "dev", "configurePreset": "dev", "jobs": 4},
    {"name": "other", "configurePreset": "base"}
  ],
  "testPresets": [
    {"name": "dev", "configurePreset": "dev"}
  ],
  "packagePresets": [
    {"name": "pack", "configurePreset": "dev"}
  ],
  "workflowPresets": [
    {"name": "all", "steps": [
      {"type": "configure", "name": "dev"},
      {"type": "build", "name": "dev"},
      {"type": "test", "name": "dev"}
    ]}
  ]
}
)";

inline Json json_of(const std::string& text) {
    return Json::parse(text);
}

inline Json presets_at(const Json& root, std::string_view key) {
    return root.value(key, Json::array());
}

inline Json preset_named(const Json& root, std::string_view key, std::string_view name) {
    for (const Json& preset : root.at(key)) {
        if (preset.at("name").get<std::string>() == name) {
            return preset;
        }
    }
    return Json{};
}

inline std::vector<std::string> names_in(const Json& root, std::string_view key) {
    std::vector<std::string> names;
    for (const Json& preset : presets_at(root, key)) {
        names.push_back(preset.at("name").get<std::string>());
    }
    return names;
}

} // namespace agentic_cmake::presets::fixtures
