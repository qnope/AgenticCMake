#include "loader/external_dependencies.h"

#include <algorithm>
#include <iterator>
#include <set>
#include <string>
#include <utility>

#include "model/project.h"

namespace agentic_cmake::loader {

namespace {

namespace fs = std::filesystem;

bool is_inside(const fs::path& path, const fs::path& folder) {
    const auto [mismatch, unused] = std::ranges::mismatch(folder, path);
    return mismatch == folder.end();
}

// Without a trailing separator, whose empty last element would match no path.
fs::path normal_folder(const fs::path& folder) {
    const auto normal = folder.lexically_normal();
    return normal.has_filename() ? normal : normal.parent_path();
}

// The build folder holds external sources (FetchContent) only when it does not hold the whole source
// folder, as an in-source build does.
bool is_external_source(const std::string& source_path, const fs::path& source, const fs::path& build) {
    const auto path = (source / source_path).lexically_normal();
    return !is_inside(path, source) || (!is_inside(source, build) && is_inside(path, build));
}

std::set<std::string> project_links(const std::vector<model::Target>& targets) {
    std::set<std::string> links;
    for (const auto& target : targets) {
        if (!target.external) {
            links.insert(target.dependencies.begin(), target.dependencies.end());
        }
    }
    return links;
}

// Dependencies that name no target are libraries linked by name or path.
std::vector<model::Target> library_targets(const std::vector<model::Target>& targets) {
    std::vector<model::Target> libraries;
    const auto known = [&](const std::string& name) {
        return std::ranges::contains(targets, name, &model::Target::name) ||
               std::ranges::contains(libraries, name, &model::Target::name);
    };
    for (const auto& target : targets) {
        for (const auto& dependency : target.dependencies) {
            if (!known(dependency)) {
                libraries.push_back(model::Target{.name = dependency,
                                                  .type = model::TargetType::Utility,
                                                  .directory = target.directory,
                                                  .external = true});
            }
        }
    }
    return libraries;
}

// The File API lists an imported target once per directory that imports it, with the same name.
std::vector<model::Target> unique_external_targets(std::vector<model::Target> targets) {
    std::vector<model::Target> unique;
    std::set<std::string> external_names;
    for (auto& target : targets) {
        if (!target.external || external_names.insert(target.name).second) {
            unique.push_back(std::move(target));
        }
    }
    return unique;
}

}  // namespace

std::vector<model::Directory> mark_external_directories(std::vector<model::Directory> directories,
                                                        const fs::path& source, const fs::path& build) {
    const auto normal_source = normal_folder(source);
    const auto normal_build = normal_folder(build);
    for (auto& directory : directories) {
        directory.external = is_external_source(directory.source_path, normal_source, normal_build);
    }
    return directories;
}

std::vector<model::Target> resolve_external_targets(std::vector<model::Target> targets,
                                                    const std::vector<model::Directory>& directories) {
    for (auto& target : targets) {
        target.external = target.external || directories.at(target.directory).external;
        if (target.external) {
            target.dependencies.clear();
        }
    }
    targets = unique_external_targets(std::move(targets));
    std::ranges::move(library_targets(targets), std::back_inserter(targets));
    const auto links = project_links(targets);
    std::erase_if(targets, [&](const model::Target& target) { return target.external && !links.contains(target.name); });
    return targets;
}

}  // namespace agentic_cmake::loader
