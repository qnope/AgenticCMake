#include "loader/file_api_settings.h"

#include <algorithm>
#include <vector>

#include <nlohmann/json.hpp>

#include "model/target_settings.h"

namespace agentic_cmake::loader {

namespace {

using model::SettingValue;
using nlohmann::json;

// Adds a value with no visibility, unless it is empty or already there.
void add_once(std::vector<SettingValue>& values, std::string value) {
    if (!value.empty() && std::ranges::find(values, value, &SettingValue::value) == values.end()) {
        values.push_back(SettingValue{.value = std::move(value)});
    }
}

// Fragments may carry the spaces that join them on the command line.
std::string trimmed(const std::string& text) {
    const auto first = text.find_first_not_of(" \t");
    if (first == std::string::npos) {
        return {};
    }
    return text.substr(first, text.find_last_not_of(" \t") - first + 1);
}

void add_compile_group(model::TargetSettings& settings, const json& group) {
    if (group.contains("languageStandard")) {
        add_once(settings.compile_features, group.at("language").get<std::string>() + " " +
                                                group.at("languageStandard").at("standard").get<std::string>());
    }
    for (const auto& define : group.value("defines", json::array())) {
        add_once(settings.compile_definitions, define.at("define").get<std::string>());
    }
    for (const auto& include : group.value("includes", json::array())) {
        add_once(settings.include_directories, include.at("path").get<std::string>());
    }
    for (const auto& fragment : group.value("compileCommandFragments", json::array())) {
        add_once(settings.compile_options, trimmed(fragment.at("fragment").get<std::string>()));
    }
    for (const auto& header : group.value("precompileHeaders", json::array())) {
        add_once(settings.precompile_headers, header.at("header").get<std::string>());
    }
}

}  // namespace

std::optional<std::string> link_item_name(const json& item,
                                          const std::map<std::string, std::string>& target_names) {
    if (item.contains("id")) {
        const auto found = target_names.find(item.at("id").get<std::string>());
        return found == target_names.end() ? std::nullopt : std::optional{found->second};
    }
    const auto fragment = trimmed(item.value("fragment", ""));
    return fragment.empty() || fragment.starts_with('-') ? std::nullopt : std::optional{fragment};
}

model::TargetSettings read_effective_settings(const json& reply_target,
                                              const std::map<std::string, std::string>& target_names) {
    model::TargetSettings settings;
    for (const auto& item : reply_target.value("linkLibraries", json::array())) {
        if (auto name = link_item_name(item, target_names); name && !name->starts_with('@')) {
            add_once(settings.links, std::move(*name));
        }
    }
    for (const auto& group : reply_target.value("compileGroups", json::array())) {
        add_compile_group(settings, group);
    }
    // The build generates some sources (mocs_compilation.cpp, ui_*.h, qrc_*.cpp): they are not the project's.
    for (const auto& source : reply_target.value("sources", json::array())) {
        if (!source.value("isGenerated", false)) {
            add_once(settings.sources, source.at("path").get<std::string>());
        }
    }
    return settings;
}

}  // namespace agentic_cmake::loader
