#pragma once

#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "cmake/cmake_cache.h"
#include "cmake/command_parser.h"
#include "cmake/condition.h"
#include "cmake/variable_expansion.h"
#include "loader/static_variables.h"
#include "model/project.h"

namespace agentic_cmake::loader {

// What the files read so far define.
struct ReadState {
    std::vector<model::Directory> directories{};
    std::vector<model::Target> targets{};
    std::map<std::string, std::string, std::less<>> aliases{};  // alias name to the aliased target
    std::string project_name{};  // the name of the first project() call of the top-level CMakeLists.txt
    // The model name of the last target named from an unknown value, by directory and raw name.
    std::map<std::pair<std::size_t, std::string>, std::string, std::less<>> unknown_named_targets{};
    std::vector<std::pair<std::string, std::vector<std::string>>> links{};  // target, link items as written
    // The link items and aliased targets that depend on an unknown value, kept as written: their external
    // targets are conditional.
    cmake::VariableNames unknown_link_items{};
    std::vector<cmake::CacheEntry> entries{};
    cmake::VariableNames scoped_names{};  // the names set in a scope (set, list, project)
    cmake::VariableNames shared_names{};  // the names set beyond the scope (cache, option, PARENT_SCOPE)
    // The names set in a scope and never beyond it, found by an earlier reading: where such a name holds
    // no value, it is undefined; another name without value is unknown.
    cmake::VariableNames set_names{};
    // The AUTOMOC, AUTOUIC and AUTORCC switches that the top-level CMakeLists.txt turns ON unconditionally.
    model::ProjectQtAuto qt_auto{};
};

// Runs `call` as cmake would for what the static reader knows: `set`, `unset`, `option`, `list`,
// `project`, `add_executable`, `add_library`, `add_custom_target`, `target_link_libraries`, the
// `target_*` calls whose values are declared settings (see static_target_settings.h), and the calls that
// set the AUTOMOC, AUTOUIC and AUTORCC switches (see static_qt_auto.h).
// Any other command does nothing. An argument that depends on an unknown value keeps its raw text: a
// target named or typed from one is conditional (of the default type), and a link item from one gives a
// conditional external target, unless it names a target named from the same raw text in its directory.
void run_command(const cmake::CommandCall& call, Scope& scope, ReadState& state);

// The project that `state` defines: links resolved through the aliases, without keywords nor generator
// expressions, and the names that are no target of the project as external targets.
model::Project build_project(ReadState state);

}  // namespace agentic_cmake::loader
