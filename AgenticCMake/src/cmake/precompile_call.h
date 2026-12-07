#pragma once

#include <string>
#include <string_view>

#include "cmake/fwd_decls.h"

namespace agentic_cmake::cmake {

// The text, without final newline, of the `target_precompile_headers` call of `target`: the one-line call
// `target_precompile_headers(<target> REUSE_FROM <reuse>)` when `reuse` is not empty, else the call of `headers`
// in the format of target_call; no text when there is neither.
std::string precompile_call(std::string_view target, const CallValues& headers, std::string_view reuse);

}  // namespace agentic_cmake::cmake
