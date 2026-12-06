#pragma once

#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "model/fwd_decls.h"
#include "model/qt_auto.h"
#include "model/target_settings.h"

namespace agentic_cmake::model {

// The target types of the CMake File API codemodel.
enum class TargetType {
    Executable,
    StaticLibrary,
    SharedLibrary,
    ModuleLibrary,
    ObjectLibrary,
    InterfaceLibrary,
    Utility,
};

// A directory of the project; parent and subdirectories are indices in Project::directories().
// The {} initializers let designated initializers omit fields without -Wmissing-field-initializers.
struct Directory {
    std::string source_path{};
    std::optional<std::size_t> parent{};
    std::vector<std::size_t> subdirectories{};
    std::vector<std::string> targets{};
    // True for a directory that is not part of the project (outside the source folder or inside the build folder).
    bool external = false;

    friend bool operator==(const Directory&, const Directory&) = default;
};

// A target of the project; directory is an index in Project::directories().
struct Target {
    std::string name{};
    TargetType type = TargetType::Utility;
    std::size_t directory = 0;
    std::vector<std::string> dependencies{};
    std::string definition_file{};
    int definition_line = 0;
    // True for a dependency that is not part of the project (imported, fetched, or linked by name or path).
    bool external = false;
    // True for a target defined under a condition that cannot be decided without running cmake.
    bool conditional = false;
    // True when the app may rename and retype the target: an add_executable or add_library call outside any
    // block body, neither ALIAS nor IMPORTED, whose name is written without variable.
    bool editable = false;
    // The settings written in the CMakeLists.txt, read by the static reader.
    TargetSettings declared{};
    // The settings computed by cmake (File API); none when cmake did not run.
    std::optional<TargetSettings> effective{};
    // The AUTOMOC, AUTOUIC and AUTORCC states, read by the static reader.
    TargetQtAuto qt_auto{};

    friend bool operator==(const Target&, const Target&) = default;
};

class Project {
public:
    // Alias name (`demo::core`) to the name of the aliased target.
    using Aliases = std::map<std::string, std::string, std::less<>>;

    Project() = default;
    Project(std::vector<Directory> directories, std::vector<Target> targets, Aliases aliases = {},
            std::string name = {}, ProjectQtAuto qt_auto = {});

    [[nodiscard]] const std::vector<Directory>& directories() const { return directories_; }
    [[nodiscard]] const std::vector<Target>& targets() const { return targets_; }
    [[nodiscard]] const Aliases& aliases() const { return aliases_; }
    // The name of the project() call of the top-level CMakeLists.txt; empty without one.
    [[nodiscard]] const std::string& name() const { return name_; }
    [[nodiscard]] const ProjectQtAuto& qt_auto() const { return qt_auto_; }

    [[nodiscard]] std::optional<Target> find_target(std::string_view name) const;

private:
    std::vector<Directory> directories_;
    std::vector<Target> targets_;
    Aliases aliases_;
    std::string name_;
    ProjectQtAuto qt_auto_;

    friend bool operator==(const Project&, const Project&) = default;
};

}  // namespace agentic_cmake::model
