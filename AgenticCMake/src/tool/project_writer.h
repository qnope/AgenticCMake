#pragma once

#include <expected>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "tool/fwd_decls.h"
#include "tool/project_edits.h"

namespace agentic_cmake::tool {

// The change of one file of the project: its path relative to the source folder, its text before (none for a
// new file) and its new text.
struct FileChange {
    std::string path{};
    std::optional<std::string> old_text{};
    std::string new_text{};

    friend bool operator==(const FileChange&, const FileChange&) = default;
};

// The text of a file of the project, by its path relative to the source folder; none when it does not exist.
using ReadFile = std::function<std::optional<std::string>(const std::string& path)>;

// The file changes, one per file in the order of their paths, or the error message when the vcpkg.json cannot
// be changed.
using ProjectChanges = std::expected<std::vector<FileChange>, std::string>;

// The file changes that turn the `loaded` project into the `pending` one: each changed target rewritten in its
// definition file, its recognized chains at their place and the chains added by an edit after its unconditional
// calls (a deleted target loses its chains too), each
// directory whose condition changed rewritten in its parent file, each new option added to the top-level file,
// each changed option rewritten and each deleted option removed in the file of its call, each new target appended to its directory file (with `add_subdirectory` in the parent file of
// a new directory), each deleted target removed, an empty file per source to create, the `find_package` and the
// vcpkg.json port of each package linked for the first time, and those of each package (`<name>::...`) no
// longer linked removed. A file whose text does not change gives no change; a change of a file outside the source
// folder is an error, never written.
// With pending disk moves, every path is the path once the moves are applied (`read` still reads the files where
// they are before them): a target moved to another folder leaves its file for the end of the file of its new folder,
// the `add_subdirectory` of each moved folder goes from its old parent to its new one, that of each removed folder
// leaves its parent, and the files of the removed folders give no change.
ProjectChanges project_changes(const Project& loaded, const PendingProject& pending, const ReadFile& read);

}  // namespace agentic_cmake::tool
