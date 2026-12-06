#pragma once

#include <nlohmann/json.hpp>

#include <expected>
#include <string>
#include <string_view>

// The JSON helpers shared by the .cpp files of vcpkg/: an internal header,
// never included by another folder.
namespace vcpkg::manifest_json {

using Json = nlohmann::ordered_json;

// The manifest as JSON, or a message that says why it is not a valid manifest
// (not JSON, root not an object, "dependencies" not an array). An empty text
// is an empty manifest. Never throws.
[[nodiscard]] std::expected<Json, std::string> parse(std::string_view manifest);

// The text of `json`, indented by 2 spaces and ending with a newline.
[[nodiscard]] std::string to_text(const Json& json);

// Whether `entry` (a string, or an object with "name") is named `name`.
[[nodiscard]] bool has_name(const Json& entry, std::string_view name);

} // namespace vcpkg::manifest_json
