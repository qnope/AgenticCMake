#include "model/project.h"

#include <algorithm>
#include <utility>

namespace agentic_cmake::model {

Project::Project(std::vector<Directory> directories, std::vector<Target> targets, Aliases aliases, std::string name)
    : directories_(std::move(directories)),
      targets_(std::move(targets)),
      aliases_(std::move(aliases)),
      name_(std::move(name)) {}

std::optional<Target> Project::find_target(std::string_view name) const {
    const auto found = std::ranges::find(targets_, name, &Target::name);
    if (found == targets_.end()) {
        return std::nullopt;
    }
    return *found;
}

}  // namespace agentic_cmake::model
