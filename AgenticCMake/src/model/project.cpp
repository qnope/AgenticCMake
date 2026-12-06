#include "model/project.h"

#include <algorithm>
#include <utility>

namespace agentic_cmake::model {

Project::Project(std::vector<Directory> directories, std::vector<Target> targets, Aliases aliases, std::string name,
                 ProjectQtAuto qt_auto, std::vector<DeclaredOption> options)
    : directories_(std::move(directories)),
      targets_(std::move(targets)),
      aliases_(std::move(aliases)),
      name_(std::move(name)),
      qt_auto_(qt_auto),
      options_(std::move(options)) {}

std::optional<Target> Project::find_target(std::string_view name) const {
    const auto found = std::ranges::find(targets_, name, &Target::name);
    if (found == targets_.end()) {
        return std::nullopt;
    }
    return *found;
}

std::optional<DeclaredOption> Project::find_option(std::string_view name) const {
    const auto found = std::ranges::find(options_, name, &DeclaredOption::name);
    if (found == options_.end()) {
        return std::nullopt;
    }
    return *found;
}

Project Project::with_targets(std::vector<Directory> directories, std::vector<Target> targets) const {
    auto project = *this;
    project.directories_ = std::move(directories);
    project.targets_ = std::move(targets);
    return project;
}

Project Project::with_aliases(Aliases aliases) const {
    auto project = *this;
    project.aliases_ = std::move(aliases);
    return project;
}

Project Project::with_qt_auto(ProjectQtAuto qt_auto) const {
    auto project = *this;
    project.qt_auto_ = qt_auto;
    return project;
}

Project Project::with_options(std::vector<DeclaredOption> options) const {
    auto project = *this;
    project.options_ = std::move(options);
    return project;
}

}  // namespace agentic_cmake::model
