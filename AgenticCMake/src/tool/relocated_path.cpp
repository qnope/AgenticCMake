#include "tool/relocated_path.h"

#include <algorithm>
#include <optional>
#include <ranges>

namespace agentic_cmake::tool {

namespace {

constexpr std::string_view CurrentSourceDir = "${CMAKE_CURRENT_SOURCE_DIR}";

using Segments = std::vector<std::string>;

// The segments of a path, with "." and empty segments dropped and ".." resolved; nothing when ".." goes above the
// project root.
std::optional<Segments> normalized(std::string_view path) {
    Segments segments;
    for (const auto part : std::views::split(path, '/')) {
        const std::string_view segment{part};
        if (segment.empty() || segment == ".") {
            continue;
        }
        if (segment != "..") {
            segments.emplace_back(segment);
        } else if (segments.empty()) {
            return std::nullopt;
        } else {
            segments.pop_back();
        }
    }
    return segments;
}

std::string joined(const Segments& segments) {
    std::string path;
    for (const auto& segment : segments) {
        path += path.empty() ? segment : "/" + segment;
    }
    return path;
}

std::string normalized_text(std::string_view path) {
    return joined(normalized(path).value_or(Segments{}));
}

std::string child_path(std::string_view folder, std::string_view relative) {
    return folder.empty() ? std::string{relative} : std::string{folder} + "/" + std::string{relative};
}

// The rest of `path` under `folder` ("" for the folder itself), or nothing when `path` is not in `folder`.
std::optional<std::string> path_under(std::string_view path, std::string_view folder) {
    if (path == folder) {
        return std::string{};
    }
    if (folder.empty()) {
        return std::string{path};
    }
    if (path.starts_with(folder) && path.size() > folder.size() && path[folder.size()] == '/') {
        return std::string{path.substr(folder.size() + 1)};
    }
    return std::nullopt;
}

std::optional<std::string> moved_file(const std::string& path, const Relocation& relocation) {
    const auto is_path = [&path](const PathMove& move) { return normalized_text(move.from) == path; };
    if (const auto move = std::ranges::find_if(relocation.file_moves, is_path); move != relocation.file_moves.end()) {
        return normalized_text(move->to);
    }
    return std::nullopt;
}

std::optional<std::string> moved_with_folder(const std::string& path, const Relocation& relocation) {
    for (const auto& move : relocation.folder_moves) {
        if (const auto rest = path_under(path, normalized_text(move.from))) {
            return normalized_text(child_path(move.to, *rest));
        }
    }
    return std::nullopt;
}

// True when every listed file of the old folder moves with the target, at the same place under the new folder.
bool folder_moves_with_target(const Relocation& relocation) {
    const auto old_folder = normalized_text(relocation.old_folder);
    const auto new_folder = normalized_text(relocation.new_folder);
    const auto moves_with_target = [&](const std::string& file) {
        const auto path = normalized_text(file);
        const auto rest = path_under(path, old_folder);
        return rest && moved_file(path, relocation) == normalized_text(child_path(new_folder, *rest));
    };
    return old_folder != new_folder && std::ranges::all_of(relocation.folder_files, moves_with_target);
}

std::string new_place(const std::string& path, const Relocation& relocation) {
    if (auto moved = moved_file(path, relocation)) {
        return *moved;
    }
    if (auto moved = moved_with_folder(path, relocation)) {
        return *moved;
    }
    if (path == normalized_text(relocation.old_folder) && folder_moves_with_target(relocation)) {
        return normalized_text(relocation.new_folder);
    }
    return path;
}

// The path of `to` from the folder `from`, "." for the folder itself.
std::string relative_path(const Segments& from, const Segments& to) {
    const auto common = std::ranges::mismatch(from, to);
    Segments segments(static_cast<std::size_t>(from.end() - common.in1), "..");
    segments.insert(segments.end(), common.in2, to.end());
    return segments.empty() ? "." : joined(segments);
}

bool is_kept_as_written(std::string_view relative) {
    const auto is_absolute = relative.starts_with('/') || relative.starts_with('\\') ||
                             (relative.size() > 1 && relative[1] == ':');
    return is_absolute || relative.contains("$<") || relative.contains("${");
}

// The part of the value relative to the folder of the target, without its `${CMAKE_CURRENT_SOURCE_DIR}` prefix;
// nothing when the value is kept as written.
std::optional<std::string_view> relative_part(std::string_view value) {
    auto relative = value;
    if (value.starts_with(CurrentSourceDir)) {
        relative = value.substr(CurrentSourceDir.size());
        if (!relative.empty() && !relative.starts_with('/')) {
            return std::nullopt;
        }
        relative = relative.empty() ? relative : relative.substr(1);
    }
    return is_kept_as_written(relative) ? std::nullopt : std::optional{relative};
}

std::string with_prefix_of(std::string_view value, const std::string& path) {
    if (!value.starts_with(CurrentSourceDir)) {
        return path;
    }
    return path == "." ? std::string{CurrentSourceDir} : std::string{CurrentSourceDir} + "/" + path;
}

}  // namespace

std::string relocated_path(std::string_view value, const Relocation& relocation) {
    const auto relative = relative_part(value);
    const auto old_path = relative ? normalized(child_path(relocation.old_folder, *relative)) : std::nullopt;
    if (!old_path) {
        return std::string{value};
    }
    const auto new_path = normalized(new_place(joined(*old_path), relocation)).value_or(Segments{});
    const auto old_folder = normalized(relocation.old_folder).value_or(Segments{});
    const auto new_folder = normalized(relocation.new_folder).value_or(Segments{});
    if (new_path == *old_path && new_folder == old_folder) {
        return std::string{value};
    }
    return with_prefix_of(value, relative_path(new_folder, new_path));
}

}  // namespace agentic_cmake::tool
