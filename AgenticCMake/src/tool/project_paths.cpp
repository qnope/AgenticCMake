#include "tool/project_paths.h"

#include <filesystem>
#include <utility>

#include "model/target_settings.h"

namespace agentic_cmake::tool {

namespace {

constexpr std::string_view CurrentSourceDir = "${CMAKE_CURRENT_SOURCE_DIR}";

}  // namespace

std::string folder_key(std::string_view source_path) {
    return source_path == "." ? std::string{} : std::string{source_path};
}

std::string child_path(std::string_view folder, std::string_view rest) {
    return folder.empty() ? std::string{rest} : std::string{folder} + "/" + std::string{rest};
}

std::optional<std::string> path_under(std::string_view path, std::string_view folder) {
    if (path == folder) {
        return std::string{};
    }
    if (folder.empty() || (path.starts_with(folder) && path.size() > folder.size() && path[folder.size()] == '/')) {
        return std::string{path.substr(folder.empty() ? 0 : folder.size() + 1)};
    }
    return std::nullopt;
}

std::optional<std::string> listed_path(std::string_view value, std::string_view folder) {
    auto relative = value;
    if (relative.starts_with(CurrentSourceDir)) {
        relative.remove_prefix(CurrentSourceDir.size());
        if (!relative.empty() && !relative.starts_with('/')) {
            return std::nullopt;
        }
        relative = relative.empty() ? relative : relative.substr(1);
    }
    if (relative.starts_with('/') || relative.contains(':') || relative.contains("${") || relative.contains("$<")) {
        return std::nullopt;
    }
    auto path = std::filesystem::path{child_path(folder, relative)}.lexically_normal().generic_string();
    while (path.ends_with('/')) {
        path.pop_back();
    }
    if (path == "." || path.empty()) {
        return std::string{};
    }
    return path.starts_with("..") ? std::nullopt : std::optional{path};
}

std::vector<std::string> listed_paths(const std::vector<SettingValue>& values, std::string_view folder) {
    std::vector<std::string> paths;
    for (const auto& value : values) {
        if (auto path = listed_path(value.value, folder)) {
            paths.push_back(*std::move(path));
        }
    }
    return paths;
}

}  // namespace agentic_cmake::tool
