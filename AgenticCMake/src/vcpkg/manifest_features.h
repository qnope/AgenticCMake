#pragma once

#include "vcpkg/fwd_decls.h"
#include "vcpkg/vcpkg_manifest.h"

#include <string>
#include <string_view>
#include <vector>

namespace vcpkg {

// Returns the text of the vcpkg.json `manifest` where the dependency `port`
// holds each of `features` once: a string entry becomes the object entry
// {"name": port, "features": [...]}, an object entry gets the missing features
// appended, and a missing port is appended (as its name alone when `features`
// is empty). Formatted like add_port.
[[nodiscard]] ManifestResult add_port_features(std::string_view manifest, std::string_view port,
                                               const std::vector<std::string>& features);

// Returns the text of `manifest` where the object entry of `port` no longer
// holds `features`; an entry left with no feature and no other key becomes its
// name alone. A string entry or a missing port is left as it is. Formatted like
// add_port.
[[nodiscard]] ManifestResult remove_port_features(std::string_view manifest, std::string_view port,
                                                  const std::vector<std::string>& features);

} // namespace vcpkg
