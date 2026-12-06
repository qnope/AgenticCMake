#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "tool/fwd_decls.h"

namespace agentic_cmake::tool {

// A file or folder moving on disk; both paths are relative to the project root, separated by '/'.
struct PathMove {
    std::string from{};
    std::string to{};
};

// The moves seen by a target whose path values are relocated. Every path is relative to the project root, with ""
// for the top-level folder.
struct Relocation {
    // The folder of the target before and after the move (the same when only a folder around it moves).
    std::string old_folder{};
    std::string new_folder{};
    // The files and the folders that move on disk; a file move wins over the folder move that holds the file.
    std::vector<PathMove> file_moves{};
    std::vector<PathMove> folder_moves{};
    // The files of old_folder (outside its project subfolders) that its targets list: when they all move with the
    // target to new_folder, old_folder itself counts as moved there.
    std::vector<std::string> folder_files{};
};

// Gives the new text of the path value of a target (a source, an include directory) so that it names the same file
// or folder as before the move, or its new place when it moves too. A relative value stays relative, a value under
// `${CMAKE_CURRENT_SOURCE_DIR}` keeps that prefix. An absolute path, a value with another variable or with a
// generator expression, or a value that does not change place is returned as written.
std::string relocated_path(std::string_view value, const Relocation& relocation);

}  // namespace agentic_cmake::tool
