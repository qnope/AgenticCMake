#pragma once

#include <vector>

#include <nlohmann/json_fwd.hpp>

#include "loader/fwd_decls.h"

namespace agentic_cmake::loader {

// The target entries of a File API codemodel configuration, abstract targets (interface libraries) included,
// without the utility targets that Visual Studio and Xcode add on their own.
std::vector<nlohmann::json> target_entries(const nlohmann::json& configuration);

// Whether a target reply file says that CMake added the target on its own, such as the `<target>_autogen`
// targets of Qt.
bool is_generator_provided(const nlohmann::json& reply_target);

}  // namespace agentic_cmake::loader
