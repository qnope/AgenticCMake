#pragma once

#include <string>

#include <nlohmann/json_fwd.hpp>

namespace agentic_cmake::loader {

// Where a target is defined: a source-relative or absolute path with `/` separators, and its line, 0 if unknown.
struct Definition {
    std::string file;
    int line = 0;
};

// Starts at the target's add_* call and follows the callers up to the call in the CMakeLists.txt
// of the target's directory. A node without a positive line is not a call: the root of a file,
// or the marker {line: -1} of a deferred call. Without such a call, no line.
Definition read_definition(const nlohmann::json& reply_target, const std::string& directory_source);

}  // namespace agentic_cmake::loader
