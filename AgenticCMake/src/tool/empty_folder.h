#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "tool/fwd_decls.h"

namespace agentic_cmake::tool {

// What a folder of the project holds: the names of the files and folders in it on disk (none for a folder that
// the pending edits create), and the text of its CMakeLists.txt as the pending edits leave it.
struct FolderContent {
    std::vector<std::string> entries{};
    std::string cmake_lists{};
};

// Reads the content of a folder, given its path relative to the source folder (`libs/foo`).
using FolderReader = std::function<FolderContent(const std::string& folder)>;

// The pending project without the folder at `folder` (relative to the source folder) when the pending edits
// leave it empty: no target, no project subfolder, nothing on disk but its CMakeLists.txt, and no command in
// it (only comments or blank lines). Its parent no longer has it as a subfolder. The top-level folder is never
// removed; any other folder is kept unchanged.
PendingProject without_empty_folder(const PendingProject& pending, std::string_view folder,
                                    const FolderReader& read_folder);

}  // namespace agentic_cmake::tool
