#pragma once

#include <expected>
#include <string>

#include "cmake/fwd_decls.h"

namespace agentic_cmake::tool {

// The value that cmake gets when the entry is set to `value`: a BOOL takes ON / OFF, or TRUE / FALSE / 1 / 0
// in any case, written ON / OFF; any other type but INTERNAL takes the text unchanged. Refused with a message
// for an INTERNAL entry, for another value of a BOOL, and with "No change" for the value the entry already has.
std::expected<std::string, std::string> check_variable_value(const cmake::CacheEntry& entry,
                                                             const std::string& value);

}  // namespace agentic_cmake::tool
