#pragma once

#include <map>
#include <optional>
#include <string>

#include <nlohmann/json_fwd.hpp>

#include "loader/fwd_decls.h"

namespace agentic_cmake::loader {

// The target that a link item of the File API names by its id, or the library its fragment names;
// a flag (a fragment starting with `-`) names none.
std::optional<std::string> link_item_name(const nlohmann::json& item,
                                          const std::map<std::string, std::string>& target_names);

// The settings cmake computed for a target, from its File API reply: compile features, definitions,
// include directories and options from its compile groups, sources and links; each value once, in the
// order of its first appearance, with no visibility; the links leave out the targets cmake adds on its own
// (names starting with `@`, such as `@cmake_cxx_std`). `target_names` maps the target ids of the codemodel
// to their names.
model::TargetSettings read_effective_settings(const nlohmann::json& reply_target,
                                              const std::map<std::string, std::string>& target_names);

}  // namespace agentic_cmake::loader
