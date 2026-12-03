#include "cmake/cmake_cache.h"

#include <fstream>
#include <map>
#include <optional>
#include <ranges>
#include <set>
#include <string_view>

namespace agentic_cmake::cmake {

namespace {

constexpr std::string_view AdvancedSuffix = "-ADVANCED";
constexpr std::string_view StringsSuffix = "-STRINGS";

// Parses "NAME:TYPE=VALUE"; the value may contain '='.
std::optional<CacheEntry> parse_entry(std::string_view line) {
    const auto equal = line.find('=');
    if (equal == std::string_view::npos) {
        return std::nullopt;
    }
    const auto key = line.substr(0, equal);
    const auto colon = key.rfind(':');
    if (colon == std::string_view::npos) {
        return std::nullopt;
    }
    return CacheEntry{.name = std::string(key.substr(0, colon)),
                      .type = std::string(key.substr(colon + 1)),
                      .value = std::string(line.substr(equal + 1))};
}

void append_help(std::string& help, std::string_view line) {
    if (!help.empty()) {
        help += '\n';
    }
    help += line;
}

// The name of the entry that an INTERNAL "NAME<suffix>" entry describes, or "" for another entry.
std::string described_name(const CacheEntry& entry, std::string_view suffix) {
    if (entry.type == "INTERNAL" && entry.name.ends_with(suffix)) {
        return entry.name.substr(0, entry.name.size() - suffix.size());
    }
    return {};
}

std::vector<std::string> split_list(std::string_view list) {
    std::vector<std::string> items;
    for (const auto item : std::views::split(list, ';')) {
        items.emplace_back(std::string_view(item));
    }
    return items;
}

// The properties that INTERNAL entries give to other entries.
struct Properties {
    std::set<std::string> advanced;
    std::map<std::string, std::vector<std::string>> strings;

    void read(const CacheEntry& entry) {
        if (auto name = described_name(entry, AdvancedSuffix); !name.empty() && entry.value == "1") {
            advanced.insert(std::move(name));
        }
        if (auto name = described_name(entry, StringsSuffix); !name.empty()) {
            strings[std::move(name)] = split_list(entry.value);
        }
    }

    void apply(CacheEntry& entry) const {
        entry.advanced = advanced.contains(entry.name);
        if (const auto found = strings.find(entry.name); found != strings.end()) {
            entry.strings = found->second;
        }
    }
};

// INTERNAL entries are hidden, except the two that locate cmake and the source directory.
bool is_listed(const CacheEntry& entry) {
    return entry.type != "INTERNAL" || entry.name == "CMAKE_COMMAND" || entry.name == "CMAKE_HOME_DIRECTORY";
}

}  // namespace

std::expected<std::vector<CacheEntry>, std::string> read_cmake_cache(const std::filesystem::path& path) {
    std::ifstream file(path);
    if (!file) {
        return std::unexpected("Cannot read the CMake cache " + path.string());
    }
    std::vector<CacheEntry> entries;
    Properties properties;
    std::string help;
    for (std::string line; std::getline(file, line);) {
        if (line.ends_with('\r')) {
            line.pop_back();
        }
        if (line.starts_with("//")) {
            append_help(help, std::string_view(line).substr(2));
            continue;
        }
        auto entry = line.starts_with('#') ? std::nullopt : parse_entry(line);
        if (entry) {
            properties.read(*entry);
            if (is_listed(*entry)) {
                entry->help = std::move(help);
                entries.push_back(std::move(*entry));
            }
        }
        help.clear();
    }
    for (auto& entry : entries) {
        properties.apply(entry);
    }
    return entries;
}

} // namespace agentic_cmake::cmake
