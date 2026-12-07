#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace agentic_cmake::cmake {

enum class CMakeSeverity { Error, Warning, Deprecation };

// One error, warning or deprecation warning printed by cmake.
struct CMakeMessage {
    CMakeSeverity severity = CMakeSeverity::Error;
    std::optional<std::string> file;  // as cmake printed it, relative to the source folder or absolute
    std::optional<int> line;
    std::string text;  // the indented lines without their common indentation, then the call stack

    bool operator==(const CMakeMessage&) const = default;
};

// The messages of a cmake output, in the order of the output; the other lines are left out.
std::vector<CMakeMessage> parse_cmake_messages(std::string_view output);

// The file of `message`, under `source` when it is relative; nothing when the message has no file.
std::optional<std::filesystem::path> message_location(const CMakeMessage& message,
                                                      const std::filesystem::path& source);

}  // namespace agentic_cmake::cmake
