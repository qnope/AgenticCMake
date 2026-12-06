#pragma once

#include <cstddef>
#include <expected>
#include <filesystem>
#include <functional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "model/pending_project.h"
#include "model/project.h"
#include "model/target_settings.h"
#include "tool/fwd_decls.h"

namespace agentic_cmake::tool {

// Appends a declared value to a category of a target. Adding a value already there with the same visibility
// changes nothing. Refused for an external target, or for a visibility other than INTERFACE on an interface
// library.
EditResult add_value(const PendingProject& pending, std::string_view target, SettingCategory category,
                     std::string value, Visibility visibility);

// Removes, rewrites or changes the visibility of the declared value at `index` of a category of a target.
// Refused for a locked value, an external target, or a visibility other than INTERFACE on an interface library.
EditResult remove_value(const PendingProject& pending, std::string_view target, SettingCategory category,
                        std::size_t index);
EditResult change_value(const PendingProject& pending, std::string_view target, SettingCategory category,
                        std::size_t index, std::string value);
EditResult change_visibility(const PendingProject& pending, std::string_view target, SettingCategory category,
                             std::size_t index, Visibility visibility);

// Adds the PRIVATE source `path`, relative to the directory of the target; a file that does not exist on disk
// is added to the sources to create.
EditResult add_source(const PendingProject& pending, std::string_view target, const std::string& path);

// Links the imported target of a vcpkg package to a target, and records the package.
EditResult link_package(const PendingProject& pending, std::string_view target, const LinkedPackage& package,
                        Visibility visibility);

// Changes the value or the visibility of a declared value, as change_value or change_visibility.
EditResult apply_value_edit(const PendingProject& pending, const ValueEdit& edit);

}  // namespace agentic_cmake::tool
