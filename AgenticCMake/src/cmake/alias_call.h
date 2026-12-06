#pragma once

#include <string>
#include <string_view>

#include "cmake/call_format.h"

namespace agentic_cmake::cmake {

// The text, without final newline, of the call that creates the alias `alias` of `target` of
// `type`: `add_executable(alias ALIAS target)` or `add_library(alias ALIAS target)`.
std::string alias_call(std::string_view alias, std::string_view target, AddCallType type);

}  // namespace agentic_cmake::cmake
