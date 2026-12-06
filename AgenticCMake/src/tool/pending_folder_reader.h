#pragma once

#include "tool/empty_folder.h"
#include "tool/fwd_decls.h"

namespace agentic_cmake::tool {

// A reader of the folders as the pending edits leave them, built on `read_folder`, which reads them on disk.
// A folder that a pending folder move puts in place (itself or one of its parents) is read on disk at its old place.
// The entries that the disk moves of `pending` move away are left out, and so is a folder whose entries all move
// away, while the first name of each place that they move to in the folder is added; the CMakeLists.txt is without the calls of the targets that it defines and that the pending project now
// has in another folder.
FolderReader pending_folder_reader(const PendingProject& pending, FolderReader read_folder);

}  // namespace agentic_cmake::tool
