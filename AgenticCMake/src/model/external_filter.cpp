#include "model/external_filter.h"

#include <set>
#include <string>
#include <utility>
#include <vector>

#include "model/project.h"

namespace agentic_cmake::model {

namespace {

std::set<std::string> external_target_names(const Project& project) {
    std::set<std::string> names;
    for (const auto& target : project.targets()) {
        if (target.external) {
            names.insert(target.name);
        }
    }
    return names;
}

std::vector<std::string> without_names(std::vector<std::string> names, const std::set<std::string>& removed) {
    std::erase_if(names, [&removed](const std::string& name) { return removed.contains(name); });
    return names;
}

}  // namespace

Project without_external_targets(const Project& project) {
    const auto external_names = external_target_names(project);

    auto directories = project.directories();
    for (auto& directory : directories) {
        directory.targets = without_names(std::move(directory.targets), external_names);
    }

    std::vector<Target> targets;
    for (const auto& target : project.targets()) {
        if (!target.external) {
            targets.push_back(target);
            targets.back().dependencies = without_names(std::move(targets.back().dependencies), external_names);
        }
    }
    return Project{std::move(directories), std::move(targets), Project::Aliases{}, {}, {}, project.options()};
}

}  // namespace agentic_cmake::model
