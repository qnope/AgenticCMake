#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace agentic_cmake::cmake {

// The values of a `target_*` call, by visibility, each list in its written order.
struct CallValues {
    std::vector<std::string> no_visibility{};
    std::vector<std::string> public_values{};
    std::vector<std::string> private_values{};
    std::vector<std::string> interface_values{};
};

// The type of target that an `add_*` call creates.
enum class AddCallType {
    Executable,
    StaticLibrary,
    SharedLibrary,
    ModuleLibrary,
    ObjectLibrary,
    InterfaceLibrary,
};

// The text, without final newline, of the call `command(target ...)` with `values`.
std::string target_call(std::string_view command, std::string_view target, const CallValues& values);

// The text, without final newline, of the `add_*` call that creates `target` of `type`; a library with no type
// keyword when `type_keyword` is false, its type then coming from cmake (`BUILD_SHARED_LIBS`).
std::string add_call(AddCallType type, std::string_view target, bool type_keyword = true);

}  // namespace agentic_cmake::cmake
