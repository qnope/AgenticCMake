module;

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

export module agentic_cmake.model.project;

export namespace agentic_cmake::model {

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
struct Directory {
    std::string source_path;
    std::optional<std::size_t> parent;
    std::vector<std::size_t> subdirectories;
    std::vector<std::string> targets;
};

// A target of the project; directory is an index in Project::directories().
struct Target {
    std::string name;
    TargetType type = TargetType::Utility;
    std::size_t directory = 0;
    std::vector<std::string> dependencies;
    std::string definition_file;
    int definition_line = 0;
};

class Project {
public:
    Project() = default;
    Project(std::vector<Directory> directories, std::vector<Target> targets)
        : directories_(std::move(directories)), targets_(std::move(targets)) {}

    [[nodiscard]] const std::vector<Directory>& directories() const { return directories_; }
    [[nodiscard]] const std::vector<Target>& targets() const { return targets_; }

    [[nodiscard]] std::optional<Target> find_target(std::string_view name) const {
        const auto found = std::ranges::find(targets_, name, &Target::name);
        if (found == targets_.end()) {
            return std::nullopt;
        }
        return *found;
    }

private:
    std::vector<Directory> directories_;
    std::vector<Target> targets_;
};

}  // namespace agentic_cmake::model
