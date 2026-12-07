#include "cmake/precompile_call.h"

#include "cmake/call_format.h"

namespace agentic_cmake::cmake {

std::string precompile_call(std::string_view target, const CallValues& headers, std::string_view reuse) {
    constexpr std::string_view Command = "target_precompile_headers";
    if (reuse.empty()) {
        return target_call(Command, target, headers);
    }
    return std::string{Command} + "(" + std::string{target} + " REUSE_FROM " + std::string{reuse} + ")";
}

}  // namespace agentic_cmake::cmake
