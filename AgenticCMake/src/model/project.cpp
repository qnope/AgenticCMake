#include "model/project.h"

#include <algorithm>
#include <utility>

namespace agentic_cmake::model {

Project::Project(std::vector<Directory> directories, std::vector<Target> targets, Aliases aliases,
                 std::vector<DeclaredOption> options)
    : directories_(std::move(directories)),
      targets_(std::move(targets)),
      aliases_(std::move(aliases)),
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
    return Project{std::move(directories), std::move(targets), aliases_, options_};
}

}  // namespace agentic_cmake::model
