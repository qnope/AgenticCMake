#include "tool/empty_folder.h"

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

#include "cmake/command_parser.h"
#include "model/pending_project.h"
#include "model/project.h"

namespace agentic_cmake::tool {

namespace {

bool is_left_empty(const Directory& directory, const FolderReader& read_folder) {
    if (!directory.parent || !directory.targets.empty() || !directory.subdirectories.empty()) {
        return false;
    }
    const auto content = read_folder(directory.source_path);
    return std::ranges::all_of(content.entries, [](const std::string& entry) { return entry == "CMakeLists.txt"; }) &&
           cmake::parse_commands(content.cmake_lists).empty();
}

// The index that `index` becomes once the directory at `removed` is erased.
std::size_t shifted(std::size_t index, std::size_t removed) { return index > removed ? index - 1 : index; }

// The directories without the one at `removed`, whose indices are shifted in the parents and subdirectories.
std::vector<Directory> without_directory(std::vector<Directory> directories, std::size_t removed) {
    directories.erase(directories.begin() + static_cast<std::ptrdiff_t>(removed));
    for (auto& directory : directories) {
        if (directory.parent) {
            directory.parent = shifted(*directory.parent, removed);
        }
        std::erase(directory.subdirectories, removed);
        for (auto& subdirectory : directory.subdirectories) {
            subdirectory = shifted(subdirectory, removed);
        }
    }
    return directories;
}

}  // namespace

PendingProject without_empty_folder(const PendingProject& pending, std::string_view folder,
                                    const FolderReader& read_folder) {
    const auto& directories = pending.project.directories();
    const auto found = std::ranges::find(directories, folder, &Directory::source_path);
    if (found == directories.end() || !is_left_empty(*found, read_folder)) {
        return pending;
    }
    const auto removed = static_cast<std::size_t>(found - directories.begin());
    auto targets = pending.project.targets();
    for (auto& target : targets) {
        target.directory = shifted(target.directory, removed);
    }
    auto result = pending;
    result.project = Project{without_directory(directories, removed), std::move(targets), pending.project.aliases(),
                             pending.project.name(), pending.project.qt_auto()};
    return result;
}

}  // namespace agentic_cmake::tool
