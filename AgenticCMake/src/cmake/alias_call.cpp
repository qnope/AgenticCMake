#include "cmake/alias_call.h"

#include <format>

namespace agentic_cmake::cmake {

std::string alias_call(std::string_view alias, std::string_view target, AddCallType type) {
    const std::string_view command = type == AddCallType::Executable ? "add_executable" : "add_library";
    return std::format("{}({} ALIAS {})", command, alias, target);
}

}  // namespace agentic_cmake::cmake
