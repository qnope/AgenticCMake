#include "model/cache_variable_choices.h"

#include <algorithm>
#include <array>
#include <string_view>

namespace agentic_cmake::model {

namespace {

struct KnownVariable {
    std::string_view name;
    std::string_view type;
};

constexpr std::array<KnownVariable, 3> KnownVariables{{{"CMAKE_BUILD_TYPE", "STRING"},
                                                       {"BUILD_SHARED_LIBS", "BOOL"},
                                                       {"CMAKE_EXPORT_COMPILE_COMMANDS", "BOOL"}}};

std::optional<cmake::CacheEntry> find_entry(const std::string& name, const std::vector<cmake::CacheEntry>& cache) {
    const auto entry = std::ranges::find(cache, name, &cmake::CacheEntry::name);
    return entry == cache.end() ? std::nullopt : std::optional{*entry};
}

bool is_suggested(const cmake::CacheEntry& entry) {
    const bool known = std::ranges::contains(KnownVariables, entry.name, &KnownVariable::name);
    return !known && entry.type != "INTERNAL" && entry.type != "STATIC";
}

}  // namespace

std::vector<std::string> cache_variable_choices(const std::string& name, const std::vector<cmake::CacheEntry>& cache) {
    if (const auto entry = find_entry(name, cache); entry && !entry->strings.empty()) {
        return entry->strings;
    }
    if (name == "CMAKE_BUILD_TYPE") {
        return {"Debug", "Release", "RelWithDebInfo", "MinSizeRel"};
    }
    return {};
}

ValueEditor cache_variable_editor(const std::vector<std::string>& choices, const std::string& type) {
    if (!choices.empty()) {
        return ValueEditor::ComboBox;
    }
    return type == "BOOL" ? ValueEditor::CheckBox : ValueEditor::LineEdit;
}

std::optional<std::string> default_cache_variable_type(const std::string& name,
                                                       const std::vector<cmake::CacheEntry>& cache) {
    if (const auto known = std::ranges::find(KnownVariables, name, &KnownVariable::name);
        known != KnownVariables.end()) {
        return std::string{known->type};
    }
    if (const auto entry = find_entry(name, cache)) {
        return entry->type;
    }
    return std::nullopt;
}

std::vector<std::string> cache_variable_suggestions(const std::vector<cmake::CacheEntry>& cache) {
    std::vector<std::string> cache_names;
    for (const auto& entry : cache) {
        if (is_suggested(entry)) {
            cache_names.push_back(entry.name);
        }
    }
    std::ranges::sort(cache_names);
    const auto [first_duplicate, end] = std::ranges::unique(cache_names);
    cache_names.erase(first_duplicate, end);

    std::vector<std::string> names;
    for (const auto& known : KnownVariables) {
        names.emplace_back(known.name);
    }
    names.insert(names.end(), cache_names.begin(), cache_names.end());
    return names;
}

}  // namespace agentic_cmake::model
