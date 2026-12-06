#include "loader/declared_settings.h"

#include <utility>
#include <vector>

namespace agentic_cmake::loader {

model::Project with_declared_settings(const model::Project& loaded, const model::Project& read) {
    auto targets = loaded.targets();
    for (auto& target : targets) {
        if (const auto declared = read.find_target(target.name)) {
            target.declared = declared->declared;
            target.editable = declared->editable;
            target.qt_auto = declared->qt_auto;
        }
    }
    return model::Project{loaded.directories(), std::move(targets), read.aliases(), read.name(), read.qt_auto()};
}

}  // namespace agentic_cmake::loader
