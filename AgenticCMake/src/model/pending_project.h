#pragma once

#include <cstddef>
#include <expected>
#include <filesystem>
#include <functional>
#include <set>
#include <string>
#include <variant>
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
    // The source paths of the directories whose condition the pending edits changed.
    std::set<std::string, std::less<>> changed_directories{};
    // The sources added by the pending edits that do not exist on disk, relative to the source folder.
    std::vector<std::string> sources_to_create{};
};

// The edit of the declared value at `index` of a category of a target: its new text or its new visibility.
struct ValueEdit {
    std::string target{};
    SettingCategory category = SettingCategory::Sources;
    std::size_t index = 0;
    std::variant<std::string, Visibility> change{};

    friend bool operator==(const ValueEdit&, const ValueEdit&) = default;
};

}  // namespace agentic_cmake::model
