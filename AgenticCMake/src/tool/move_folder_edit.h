#pragma once

#include <string_view>

#include "tool/empty_folder.h"
#include "tool/fwd_decls.h"

namespace agentic_cmake::tool {

// Moves the project folder `folder` under the project folder `new_parent` (paths relative to the source folder, as
// the directories of the project write them, `.` for the top-level folder). The folder keeps its name; it and its
// subfolders take their new paths with their targets, which are marked changed; it leaves the subfolders of its old
// parent for those of `new_parent`; the pending disk moves get the folder move; the unlocked path values that cross
// its border (from inside to outside, or from outside to inside) are rewritten as by relocated_path, and the targets
// whose values change are marked changed. The old parent is then removed when the move leaves it empty, as by
// without_empty_folder. `read_folder` reads what is on disk.
// A move onto the folder itself, one of its subfolders or its current parent changes nothing. Refused for the
// top-level folder, an external folder, a folder that its parent does not add by a plain `add_subdirectory(<name>)`
// outside any block, a new parent that is not a folder of the project, and a new place where a file or folder
// already exists, on disk or in the project.
EditResult move_folder(const PendingProject& pending, std::string_view folder, std::string_view new_parent,
                       const FolderReader& read_folder);

}  // namespace agentic_cmake::tool
