#include "model/transitive_reduction.h"

#include <set>
#include <string>
#include <utility>
#include <vector>

#include "model/project.h"

namespace agentic_cmake::model {

namespace {

// The names reached from the dependencies of start, following only the targets of the project.
std::set<std::string> reached_from(const Project& project, const std::string& start) {
    std::set<std::string> reached;
    std::vector<std::string> pending{start};
    while (!pending.empty()) {
        const auto target = project.find_target(pending.back());
        pending.pop_back();
        if (!target) {
            continue;
        }
        for (const auto& dependency : target->dependencies) {
            if (reached.insert(dependency).second) {
                pending.push_back(dependency);
            }
        }
    }
    return reached;
}

// True when dependency is a target of the project that another direct dependency of target reaches
// without reaching target back. A dependency on a name that is not a target is never transitive.
bool is_transitive(const Project& project, const Target& target, const std::string& dependency) {
    if (!project.find_target(dependency)) {
        return false;
    }
    for (const auto& other : target.dependencies) {
        if (other == dependency || !project.find_target(other)) {
            continue;
        }
        const auto reached = reached_from(project, other);
        if (reached.contains(dependency) && !reached.contains(target.name)) {
            return true;
        }
    }
    return false;
}

}  // namespace

Project without_transitive_dependencies(const Project& project) {
    auto targets = project.targets();
    for (auto& target : targets) {
        std::vector<std::string> direct;
        for (const auto& dependency : target.dependencies) {
            if (!is_transitive(project, target, dependency)) {
                direct.push_back(dependency);
            }
        }
        target.dependencies = std::move(direct);
    }
    return Project{project.directories(), std::move(targets), project.aliases()};
}

}  // namespace agentic_cmake::model
