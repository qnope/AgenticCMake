#pragma once

#include <expected>
#include <string>
#include <string_view>

namespace vcpkg {

// The new text of a vcpkg.json, or a message that says why the manifest
// cannot be changed: it is not valid JSON, its root is not an object, or its
// "dependencies" is not an array. Never throws on a malformed manifest.
using ManifestResult = std::expected<std::string, std::string>;

// Returns the text of the vcpkg.json `manifest` with `port` appended to its
// "dependencies" (created when missing), unless an entry already names it (a
// string or an object with "name"). An empty text is an empty manifest. Other
// keys keep their order; the result is indented by 2 spaces and ends with a newline.
[[nodiscard]] ManifestResult add_port(std::string_view manifest, std::string_view port);

// Returns the text of `manifest` without the string and object entries of
// "dependencies" that name `port`, formatted like add_port.
[[nodiscard]] ManifestResult remove_port(std::string_view manifest, std::string_view port);

} // namespace vcpkg
