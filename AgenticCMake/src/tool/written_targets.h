#pragma once

#include <expected>
#include <string>
#include <vector>

#include "tool/fwd_decls.h"
#include "tool/project_writer.h"

namespace agentic_cmake::tool {

// The project with the lines where its created targets were written: each target with no definition line gets
// the line of its first `add_executable`/`add_library` call in its definition file, and each of its values with
// no call line the line of the first `target_*` call of its category that names it after that call. A target
// whose call is not found keeps no line.
Project with_written_lines(const Project& project, const ReadFile& read);

// Nothing, or the error that names a target with more than one `add_*` call in the new text of a CMake file of
// `changes`: the writer never writes a file that defines a target twice, even one that already did (such a file
// is left as it is, whichever of its targets is edited).
std::expected<void, std::string> check_single_definitions(const std::vector<FileChange>& changes);

}  // namespace agentic_cmake::tool
