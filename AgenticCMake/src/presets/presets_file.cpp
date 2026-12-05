#include "presets/presets_file.h"

#include <format>
#include <utility>

namespace agentic_cmake::presets {

namespace {

using PresetsResult = std::expected<PresetsFile, std::string>;

std::string_view preset_name(const Json& preset) {
    const auto name = preset.is_object() ? preset.find("name") : preset.end();
    return name != preset.end() && name->is_string() ? std::string_view{name->get_ref<const std::string&>()}
                                                     : std::string_view{};
}

std::expected<std::vector<Preset>, std::string> read_kind(const Json& root, PresetKind kind) {
    const std::string_view key = kind_key(kind);
    const auto list = root.find(key);
    if (list == root.end()) {
        return std::vector<Preset>{};
    }
    if (!list->is_array()) {
        return std::unexpected{std::format(R"(in CMakePresets.json, "{}" is not an array)", key)};
    }
    std::vector<Preset> presets;
    for (const Json& preset : *list) {
        const std::string_view name = preset_name(preset);
        if (name.empty()) {
            return std::unexpected{std::format(R"(in CMakePresets.json, a preset of "{}" has no "name")", key)};
        }
        presets.push_back(Preset{.name = std::string{name}, .fields = preset});
    }
    return presets;
}

std::vector<std::string> read_includes(const Json& root) {
    std::vector<std::string> includes;
    const auto list = root.find("include");
    if (list != root.end() && list->is_array()) {
        for (const Json& path : *list) {
            if (path.is_string()) {
                includes.push_back(path.get<std::string>());
            }
        }
    }
    return includes;
}

int read_version(const Json& root) {
    const auto version = root.find("version");
    return version != root.end() && version->is_number_integer() ? version->get<int>() : 0;
}

} // namespace

std::string_view kind_key(PresetKind kind) {
    switch (kind) {
    case PresetKind::Configure: return "configurePresets";
    case PresetKind::Build: return "buildPresets";
    case PresetKind::Test: return "testPresets";
    case PresetKind::Package: return "packagePresets";
    case PresetKind::Workflow: return "workflowPresets";
    }
    std::unreachable();
}

const std::vector<Preset>& PresetsFile::of(PresetKind kind) const {
    return presets.at(std::to_underlying(kind));
}

PresetsResult read_presets_file(std::string_view text) {
    const Json root = Json::parse(text, nullptr, false);
    if (root.is_discarded()) {
        return std::unexpected{std::string{"CMakePresets.json is not valid JSON"}};
    }
    if (!root.is_object()) {
        return std::unexpected{std::string{"CMakePresets.json is valid JSON, but its root is not an object"}};
    }
    PresetsFile file{.version = read_version(root), .includes = read_includes(root), .presets = {}};
    for (const PresetKind kind : AllPresetKinds) {
        auto presets = read_kind(root, kind);
        if (!presets) {
            return std::unexpected{std::move(presets.error())};
        }
        file.presets.at(std::to_underlying(kind)) = std::move(*presets);
    }
    return file;
}

} // namespace agentic_cmake::presets
