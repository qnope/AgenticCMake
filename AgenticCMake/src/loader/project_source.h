#pragma once

#include <expected>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "cmake/cmake_cache.h"
#include "model/project.h"

namespace agentic_cmake::loader {

// A file that a project includes but that could not be read, with the reason.
struct MissingFile {
    std::string path;  // relative to the project root
    std::string error;

    bool operator==(const MissingFile&) const = default;
};

// The texts of the files read, by path relative to the project root.
using FileTexts = std::map<std::string, std::string, std::less<>>;

// What a ProjectSource gives: the model, the variable entries, the files read and, when the project was
// configured, its build folder and the whole cmake output. A read-only project cannot be configured nor
// changed. A project whose configure failed is the one of the static reader, marked `configure_failed`.
// The {} initializers let designated initializers omit fields without -Wmissing-field-initializers.
struct SourcedProject {
    model::Project project{};
    std::vector<cmake::CacheEntry> variables{};
    FileTexts texts{};
    std::vector<MissingFile> missing_files{};
    std::optional<std::filesystem::path> build_folder{};
    bool read_only = false;
    std::string output{};
    bool configure_failed = false;
};

// Why a ProjectSource cannot read its project, and the whole cmake output when cmake ran.
struct LoadError {
    std::string message;
    std::string output{};

    bool operator==(const LoadError&) const = default;
};

// A way of reading a project: running cmake, or reading its files without cmake.
class ProjectSource {
public:
    virtual ~ProjectSource() = default;

    // The project, or an error that says why it cannot be read.
    [[nodiscard]] virtual std::expected<SourcedProject, LoadError> load() const = 0;
};

}  // namespace agentic_cmake::loader
