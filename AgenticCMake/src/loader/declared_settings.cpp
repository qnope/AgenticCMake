#include "loader/declared_settings.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "model/project.h"

namespace agentic_cmake::loader {

namespace {

// The directories of `loaded`, each with the condition of the directory of the same path in `read`.
std::vector<model::Directory> with_read_conditions(const model::Project& loaded, const model::Project& read) {
    auto directories = loaded.directories();
    for (auto& directory : directories) {
        const auto found = std::ranges::find(read.directories(), directory.source_path, &model::Directory::source_path);
        if (found != read.directories().end()) {
            directory.condition = found->condition;
            directory.condition_editable = found->condition_editable;
        }
    }
    return directories;
}

std::optional<std::size_t> index_of(const std::vector<model::Directory>& directories, const std::string& path) {
    const auto found = std::ranges::find(directories, path, &model::Directory::source_path);
    return found == directories.end() ? std::nullopt
                                      : std::optional{static_cast<std::size_t>(found - directories.begin())};
}

// Adds to `directories` and `targets` each directory of `read` that cmake did not read (its add_subdirectory is
// under a condition that was false), under its parent, with its condition and its targets, marked conditional.
void add_unread_directories(const model::Project& read, std::vector<model::Directory>& directories,
                            std::vector<model::Target>& targets) {
    for (const auto& directory : read.directories()) {
        if (directory.external || !directory.parent || index_of(directories, directory.source_path)) {
            continue;
        }
        const auto parent = index_of(directories, read.directories().at(*directory.parent).source_path);
        if (!parent) {
            continue;
        }
        const auto index = directories.size();
        directories[*parent].subdirectories.push_back(index);
        auto added = directory;
        added.parent = parent;
        added.subdirectories.clear();
        directories.push_back(std::move(added));
        for (const auto& name : directory.targets) {
            auto target = read.find_target(name);
            if (target && !std::ranges::contains(targets, name, &model::Target::name)) {
                target->directory = index;
                target->conditional = true;
                targets.push_back(std::move(*target));
            }
        }
    }
}

}  // namespace

model::Project with_declared_settings(const model::Project& loaded, const model::Project& read) {
    auto targets = loaded.targets();
    for (auto& target : targets) {
        if (const auto declared = read.find_target(target.name)) {
            target.declared = declared->declared;
            target.chains = declared->chains;
            target.chain_lines = declared->chain_lines;
            target.editable = declared->editable;
            target.qt_auto = declared->qt_auto;
        }
    }
    auto directories = with_read_conditions(loaded, read);
    add_unread_directories(read, directories, targets);
    return model::Project{std::move(directories), std::move(targets), read.aliases(), read.name(), read.qt_auto(),
                          read.options()};
}

}  // namespace agentic_cmake::loader
