#pragma once

#include <string_view>

#include "model/pending_project.h"
#include "tool/empty_folder.h"
#include "tool/fwd_decls.h"

namespace agentic_cmake::tool {

// Moves the target `target` to the project folder `folder` (its source path, `.` for the top-level folder).
//
// The files of the old folder that the target lists (in a subfolder too, not in a project subfolder) and that no
// other target lists move to the new folder with the same relative layout, as disk moves; so does an include
// directory of the target inside the old folder that no other target uses. The sources and include directories of
// the target are rewritten as by relocated_path, its other values are kept, and it is marked changed. The old
// folder is removed when the move leaves it empty, as by without_empty_folder.
//
// `read_folder` reads the folders on disk (a path relative to the source folder): their entries tell what exists
// at the new place, and the text of a CMakeLists.txt is the one on disk, before the pending edits; the edit itself
// leaves out the calls of the targets that the pending edits moved out of that folder.
//
// A move to the folder of the target changes nothing. Refused, with a message naming the target, for a target that
// is external, conditional or not editable, or that has a locked call; with a message naming the file, when a
// moved file or folder would land on one that exists on disk or in the project.
EditResult move_target(const PendingProject& pending, std::string_view target, std::string_view folder,
                       const FolderReader& read_folder);

}  // namespace agentic_cmake::tool
