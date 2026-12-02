module;

#include <algorithm>
#include <expected>
#include <filesystem>
#include <fstream>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

export module agentic_cmake.cmake.cmake_cache;

export namespace agentic_cmake::cmake {

// A variable of a CMakeCache.txt.
struct CacheEntry {
    std::string name;
    std::string type;
    std::string value;
    std::string help;
    bool advanced = false;
};

} // namespace agentic_cmake::cmake

namespace agentic_cmake::cmake {

constexpr std::string_view AdvancedSuffix = "-ADVANCED";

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

std::string advanced_name(const CacheEntry& entry) {
    if (entry.type == "INTERNAL" && entry.value == "1" && entry.name.ends_with(AdvancedSuffix)) {
        return entry.name.substr(0, entry.name.size() - AdvancedSuffix.size());
    }
    return {};
}

// INTERNAL entries are hidden, except the two that locate cmake and the source directory.
bool is_listed(const CacheEntry& entry) {
    return entry.type != "INTERNAL" || entry.name == "CMAKE_COMMAND" || entry.name == "CMAKE_HOME_DIRECTORY";
}

} // namespace agentic_cmake::cmake

export namespace agentic_cmake::cmake {

// Reads the entries of a CMakeCache.txt, without the INTERNAL ones except
// CMAKE_COMMAND and CMAKE_HOME_DIRECTORY; the error names the path.
std::expected<std::vector<CacheEntry>, std::string> read_cmake_cache(const std::filesystem::path& path) {
    std::ifstream file(path);
    if (!file) {
        return std::unexpected("Cannot read the CMake cache " + path.string());
    }
    std::vector<CacheEntry> entries;
    std::set<std::string> advanced;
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
            if (auto name = advanced_name(*entry); !name.empty()) {
                advanced.insert(std::move(name));
            }
            if (is_listed(*entry)) {
                entry->help = std::move(help);
                entries.push_back(std::move(*entry));
            }
        }
        help.clear();
    }
    for (auto& entry : entries) {
        entry.advanced = advanced.contains(entry.name);
    }
    return entries;
}

} // namespace agentic_cmake::cmake
