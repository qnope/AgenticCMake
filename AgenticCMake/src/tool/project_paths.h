#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "tool/fwd_decls.h"

namespace agentic_cmake::tool {

// The paths of the project that the move edits work on: relative to the source folder, separated by '/', with ""
// for the top-level folder.

// The path of a folder from its source path: "" for the top-level folder `.`.
std::string folder_key(std::string_view source_path);

// The path of `rest` in `folder`.
std::string child_path(std::string_view folder, std::string_view rest);

// The rest of `path` under `folder` ("" for the folder itself), or nothing when `path` is not in `folder`.
std::optional<std::string> path_under(std::string_view path, std::string_view folder);

// The path that a path value written in `folder` names; nothing for a value kept as written by relocated_path
// (absolute, with a variable other than a leading `${CMAKE_CURRENT_SOURCE_DIR}`, or a generator expression) or a
// path outside the source folder.
std::optional<std::string> listed_path(std::string_view value, std::string_view folder);

// The paths that the values written in `folder` name, as listed_path gives them, without the values kept as written.
std::vector<std::string> listed_paths(const std::vector<SettingValue>& values, std::string_view folder);

}  // namespace agentic_cmake::tool
