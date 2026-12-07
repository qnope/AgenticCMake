#include "loader/static_target_settings.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace agentic_cmake::loader {
namespace {

using model::SettingValue;
using model::TargetSettings;
using model::Visibility;
using Category = std::vector<SettingValue> TargetSettings::*;

const std::map<std::string_view, Category, std::less<>> Categories{
    {"target_link_libraries", &TargetSettings::links},
    {"target_compile_features", &TargetSettings::compile_features},
    {"target_compile_definitions", &TargetSettings::compile_definitions},
    {"target_include_directories", &TargetSettings::include_directories},
    {"target_compile_options", &TargetSettings::compile_options},
    {"target_sources", &TargetSettings::sources},
    {"target_precompile_headers", &TargetSettings::precompile_headers},
};

// The categories that the `target_*` calls write: those of Categories and the reuse of precompiled headers.
const std::array<Category, 8> CallCategories{
    &TargetSettings::links,           &TargetSettings::compile_features, &TargetSettings::compile_definitions,
    &TargetSettings::include_directories, &TargetSettings::compile_options, &TargetSettings::sources,
    &TargetSettings::precompile_headers,  &TargetSettings::precompile_reuse};

const std::map<std::string_view, Visibility, std::less<>> VisibilityKeywords{
    {"PUBLIC", Visibility::Public},
    {"PRIVATE", Visibility::Private},
    {"INTERFACE", Visibility::Interface},
    {"LINK_PUBLIC", Visibility::Public},
    {"LINK_PRIVATE", Visibility::Private},
    {"LINK_INTERFACE_LIBRARIES", Visibility::Interface},
};

constexpr std::array<std::string_view, 6> SkippedKeywords{"SYSTEM", "BEFORE", "AFTER",
                                                          "debug",  "optimized", "general"};

// The keywords of a FILE_SET of target_sources; only the values after FILES are sources.
constexpr std::array<std::string_view, 4> FileSetKeywords{"FILE_SET", "TYPE", "BASE_DIRS", "FILES"};

// The number of generator expressions that `item` opens (`$<`) less those it closes (`>`), from `depth`.
int generator_depth(std::string_view item, int depth) {
    for (std::size_t index = 0; index < item.size(); ++index) {
        if (item.substr(index).starts_with("$<")) {
            ++depth;
            ++index;
        } else if (item[index] == '>' && depth > 0) {
            --depth;
        }
    }
    return depth;
}

// The values of a call as CMake stores them: an unquoted generator expression that holds spaces or a list
// comes as several arguments, which form one value again, joined with `;`.
std::vector<std::string> whole_values(std::span<const std::string> values) {
    std::vector<std::string> result;
    auto depth = 0;
    for (const auto& value : values) {
        if (depth > 0) {
            result.back() += ';' + value;
        } else {
            result.push_back(value);
        }
        depth = generator_depth(value, depth);
    }
    return result;
}

// The values of a call with the visibility of the keyword before each, the values of a FILE_SET that
// do not follow FILES left out.
std::vector<SettingValue> visible_values(std::span<const std::string> values) {
    std::vector<SettingValue> result;
    auto visibility = Visibility::None;
    auto in_files = true;  // false from FILE_SET, TYPE or BASE_DIRS up to FILES
    for (const auto& value : whole_values(values)) {
        if (const auto keyword = VisibilityKeywords.find(value); keyword != VisibilityKeywords.end()) {
            visibility = keyword->second;
            in_files = true;
        } else if (std::ranges::contains(FileSetKeywords, value)) {
            in_files = value == "FILES";
        } else if (in_files && !std::ranges::contains(SkippedKeywords, value)) {
            result.push_back({.value = value, .visibility = visibility});
        }
    }
    return result;
}

// The value and configuration term of `text` written `$<$<CONFIG:…>:v>` or `$<$<NOT:$<CONFIG:…>>:v>`, where
// `v` holds no variable nor other generator expression; nothing for any other text.
std::optional<cmake::ConfiguredValue> configured_value(std::string_view text) {
    auto configured = cmake::read_configured_value(text);
    const auto& value = configured.value;
    if (!configured.configuration || value.contains("$<") || value.contains("${") || value.contains('@')) {
        return std::nullopt;
    }
    return configured;
}

}  // namespace

bool is_settings_command(std::string_view command) {
    return Categories.contains(command);
}

TargetSettings call_settings(std::string_view command, std::span<const std::string> values) {
    TargetSettings settings;
    if (command == "target_precompile_headers" && values.size() == 2 && values.front() == "REUSE_FROM") {
        settings.precompile_reuse.push_back({.value = values.back()});
    } else if (const auto category = Categories.find(command); category != Categories.end()) {
        settings.*(category->second) = visible_values(values);
    }
    return settings;
}

TargetSettings add_settings(bool is_library, std::span<const std::string> values) {
    static constexpr std::array<std::string_view, 3> ExecutableKeywords{"WIN32", "MACOSX_BUNDLE",
                                                                        "EXCLUDE_FROM_ALL"};
    static constexpr std::array<std::string_view, 8> LibraryKeywords{
        "STATIC", "SHARED", "MODULE", "OBJECT", "INTERFACE", "UNKNOWN", "EXCLUDE_FROM_ALL", "GLOBAL"};
    TargetSettings settings;
    for (const auto& value : whole_values(values)) {
        const auto keyword = is_library ? std::ranges::contains(LibraryKeywords, value)
                                        : std::ranges::contains(ExecutableKeywords, value);
        if (!keyword) {
            settings.sources.push_back({.value = value, .visibility = Visibility::Private});
        }
    }
    return settings;
}

bool has_variable(const cmake::Argument& argument) {
    const auto& value = argument.value;
    return value.contains("${") || value.contains("$<") || value.contains('@');
}

model::CallLock call_lock(std::span<const cmake::Argument> arguments, bool in_block, bool other_file) {
    const auto written = std::ranges::any_of(arguments, [](const cmake::Argument& argument) {
        return argument.value == "FILE_SET" || (has_variable(argument) && !configured_value(argument.value));
    });
    return written      ? model::CallLock::Written
           : in_block   ? model::CallLock::Block
           : other_file ? model::CallLock::OtherFile
                        : model::CallLock::None;
}

void set_call(TargetSettings& settings, const model::DeclaringCall& call) {
    for (const auto category : CallCategories) {
        for (auto& value : settings.*category) {
            value.call = call;
            const auto configured = call.lock == model::CallLock::Written ? std::nullopt : configured_value(value.value);
            if (configured) {
                value.value = configured->value;
                value.configuration = configured->configuration;
            }
        }
    }
}

void set_branch(TargetSettings& settings, const model::ChainBranch& branch) {
    for (const auto category : CallCategories) {
        for (auto& value : settings.*category) {
            value.branch = branch;
        }
    }
}

void append_settings(TargetSettings& settings, const TargetSettings& added) {
    for (const auto category : CallCategories) {
        const auto& values = added.*category;
        (settings.*category).insert((settings.*category).end(), values.begin(), values.end());
    }
}

}  // namespace agentic_cmake::loader
