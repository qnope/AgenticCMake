#include "loader/declared_settings.h"

#include <algorithm>
#include <utility>
#include <vector>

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

}  // namespace

model::Project with_declared_settings(const model::Project& loaded, const model::Project& read) {
    auto targets = loaded.targets();
    for (auto& target : targets) {
        if (const auto declared = read.find_target(target.name)) {
            target.declared = declared->declared;
            target.chains = declared->chains;
            target.chain_lines = declared->chain_lines;
            target.editable = declared->editable;
        }
    }
    return model::Project{with_read_conditions(loaded, read), std::move(targets), read.aliases(), read.options()};
}

}  // namespace agentic_cmake::loader
