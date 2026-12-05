#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

#include "model/fwd_decls.h"
#include "model/project.h"
#include "model/project_edits.h"

namespace agentic_cmake::model {

// A target to create: its name, its type, the index of its directory in the project, and the name of the new
// subdirectory of that directory to create it in (none to create it in the directory itself).
struct NewTarget {
    std::string name{};
    TargetType type = TargetType::Executable;
    std::size_t directory = 0;
    std::optional<std::string> subdirectory{};
};

// Renames a target and every unlocked link to it in the other targets. Refused for an empty name, a character
// outside `A-Z a-z 0-9 _ . + -`, a name used by another target, a target whose name is not editable, or when a
// locked link names the target.
EditResult rename_target(const PendingProject& pending, std::string_view target, const std::string& new_name);

// Changes the type of a target. To an interface library, its PUBLIC (and no-keyword) values become INTERFACE and
// its PRIVATE values are removed; refused when one of these values is locked, or when the type is not editable.
EditResult change_type(const PendingProject& pending, std::string_view target, TargetType type);

// Creates a target in a directory of the project, or in a new subdirectory of it. An interface library has no
// declared value; any other target has the PRIVATE source `<name>.cpp`, added as by add_source (to create when it
// is not on disk), since cmake refuses a target with no source.
// The name is refused as by rename_target; the subdirectory when it is empty, has `/` or `\`, or exists on disk
// or in the project.
EditResult create_target(const PendingProject& pending, const NewTarget& request);

// Deletes a target and every unlocked link to it. Refused when the target is not editable or a locked link
// names it.
EditResult delete_target(const PendingProject& pending, std::string_view target);

}  // namespace agentic_cmake::model
