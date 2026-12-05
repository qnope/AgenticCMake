#include "presets/presets_version.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <utility>

namespace agentic_cmake::presets {

namespace {

constexpr std::array<std::pair<std::string_view, int>, 7> NewerKeys{{
    {"buildPresets", 2},
    {"testPresets", 2},
    {"toolchainFile", 3},
    {"condition", 3},
    {"include", 4},
    {"packagePresets", 6},
    {"workflowPresets", 6},
}};

int current_version(const Json& root) {
    const auto version = root.find("version");
    return version != root.end() && version->is_number_integer() ? version->get<int>() : 0;
}

} // namespace

int version_needed_by(std::string_view key) {
    const auto newer = std::ranges::find(NewerKeys, key, &std::pair<std::string_view, int>::first);
    return newer != NewerKeys.end() ? newer->second : 1;
}

Json with_version_at_least(Json root, int version) {
    if (current_version(root) >= version) {
        return root;
    }
    if (root.contains("version")) {
        root["version"] = version;
        return root;
    }
    Json raised = Json::object();
    raised["version"] = version;
    for (auto& [key, value] : root.get_ref<Json::object_t&>()) {
        raised[key] = std::move(value);
    }
    return raised;
}

} // namespace agentic_cmake::presets
