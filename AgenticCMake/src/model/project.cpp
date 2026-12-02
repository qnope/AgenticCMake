#include "model/project.h"

#include <algorithm>
#include <utility>

namespace agentic_cmake::model {

Project::Project(std::vector<Directory> directories, std::vector<Target> targets)
    : directories_(std::move(directories)), targets_(std::move(targets)) {}

std::optional<Target> Project::find_target(std::string_view name) const {
    const auto found = std::ranges::find(targets_, name, &Target::name);
    if (found == targets_.end()) {
        return std::nullopt;
    }
    return *found;
}

}  // namespace agentic_cmake::model
