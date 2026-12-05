#pragma once

#include <cstddef>
#include <expected>
#include <filesystem>
#include <functional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "model/fwd_decls.h"
#include "model/project.h"
#include "model/target_settings.h"

namespace agentic_cmake::model {

// A category of the declared values of a target, as TargetSettings holds them.
enum class SettingCategory {
    Sources,
    IncludeDirectories,
    CompileDefinitions,
    CompileOptions,
    CompileFeatures,
    Links,
};

// A vcpkg package linked to a target: its port in vcpkg.json, its find_package name and its imported target.
struct LinkedPackage {
    std::string port{};
    std::string find_package_name{};
    std::string imported_target{};

    friend bool operator==(const LinkedPackage&, const LinkedPackage&) = default;
};

// The project as the edits not yet applied make it.
struct PendingProject {
    // The source folder of the project: directory paths, definition files and sources are relative to it.
    std::filesystem::path source_folder{};
    Project project{};
    // The vcpkg packages linked by the pending edits, in the order they were linked.
    std::vector<LinkedPackage> packages{};
    // The names of the targets that the pending edits changed.
    std::set<std::string, std::less<>> changed_targets{};
    // The sources added by the pending edits that do not exist on disk, relative to the source folder.
    std::vector<std::string> sources_to_create{};
};

// The new pending project, or the error message of a refused edit.
using EditResult = std::expected<PendingProject, std::string>;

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

}  // namespace agentic_cmake::model
