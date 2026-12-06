#pragma once

#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "cmake/block_condition.h"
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
    // The condition of the `if()` block around the add_subdirectory call of the directory; none when the call
    // is unconditional (or its condition is not editable).
    std::optional<cmake::BlockCondition> condition{};
    // True when the app may change the condition: the call is unconditional, or alone in an `if()` block
    // with no `elseif` / `else` whose condition it recognizes.
    bool condition_editable = false;

    friend bool operator==(const Directory&, const Directory&) = default;
};

// An `option()` switch declared by the project, with the file (relative to the project root) and first line
// of its call; editable when the call is outside any block, in a file of the project, and its name and
// help are written without variable. A new option, not written yet, has an empty file.
struct DeclaredOption {
    std::string name{};
    std::string help{};
    bool default_on = false;
    std::string file{};
    int line = 0;
    bool editable = false;

    friend bool operator==(const DeclaredOption&, const DeclaredOption&) = default;
};

// The lines of the body of a branch of a recognized chain: from the line after its head (`if`, `elseif` or
// `else`) to the line before the next head or the `endif`, both included; first_line is past last_line for an
// empty body, and both are 0 for a branch added by an edit.
struct BodyLines {
    int first_line = 0;
    int last_line = 0;

    friend bool operator==(const BodyLines&, const BodyLines&) = default;
};

// The lines of a recognized chain in its file (relative to the project root): from its `if` to the last
// line of its `endif`, both included, and the body of each branch, at the same index as the branches of the
// chain.
struct ChainLines {
    std::string file{};
    int first_line = 0;
    int last_line = 0;
    std::vector<BodyLines> bodies{};

    friend bool operator==(const ChainLines&, const ChainLines&) = default;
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
    // The `if` / `elseif` / `else` chains of the definition file whose values are editable, in the order of
    // their first appearance; SettingValue::branch points into them.
    std::vector<cmake::ChainConditions> chains{};
    // The lines of each chain read by the static reader, at the same index as in `chains`; a chain added by
    // an edit, not written yet, has none (its index is past the end).
    std::vector<ChainLines> chain_lines{};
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
            std::string name = {}, ProjectQtAuto qt_auto = {}, std::vector<DeclaredOption> options = {});

    [[nodiscard]] const std::vector<Directory>& directories() const { return directories_; }
    [[nodiscard]] const std::vector<Target>& targets() const { return targets_; }
    [[nodiscard]] const Aliases& aliases() const { return aliases_; }
    // The name of the project() call of the top-level CMakeLists.txt; empty without one.
    [[nodiscard]] const std::string& name() const { return name_; }
    [[nodiscard]] const ProjectQtAuto& qt_auto() const { return qt_auto_; }
    // The declared options, in the order of reading.
    [[nodiscard]] const std::vector<DeclaredOption>& options() const { return options_; }

    [[nodiscard]] std::optional<Target> find_target(std::string_view name) const;
    [[nodiscard]] std::optional<DeclaredOption> find_option(std::string_view name) const;

    // This project, with these directories and targets; everything else (aliases, name, Qt switches, declared
    // options) is kept. The other with_* keep everything but what they replace.
    [[nodiscard]] Project with_targets(std::vector<Directory> directories, std::vector<Target> targets) const;
    [[nodiscard]] Project with_aliases(Aliases aliases) const;
    [[nodiscard]] Project with_qt_auto(ProjectQtAuto qt_auto) const;
    [[nodiscard]] Project with_options(std::vector<DeclaredOption> options) const;

private:
    std::vector<Directory> directories_;
    std::vector<Target> targets_;
    Aliases aliases_;
    std::string name_;
    ProjectQtAuto qt_auto_;
    std::vector<DeclaredOption> options_;

    friend bool operator==(const Project&, const Project&) = default;
};

}  // namespace agentic_cmake::model
