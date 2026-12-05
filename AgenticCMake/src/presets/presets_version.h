#pragma once

#include "presets/fwd_decls.h"

#include <string_view>

namespace agentic_cmake::presets {

// The presets file version that introduced `key`, a root key such as
// "buildPresets" (2) or a preset field such as "toolchainFile" (3); 1 for a
// key known since the first version.
[[nodiscard]] int version_needed_by(std::string_view key);

// `root` with its "version" raised to `version` when it is lower or missing (a
// missing version is added as the first key); a high enough version is kept.
[[nodiscard]] Json with_version_at_least(Json root, int version);

} // namespace agentic_cmake::presets
