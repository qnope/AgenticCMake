#pragma once

#include <expected>
#include <string>
#include <vector>

#include "cmake/cmake_cache.h"
#include "loader/file_fetcher.h"
#include "loader/project_source.h"
#include "model/project.h"

namespace agentic_cmake::loader {

// A project read from its CMake files without running cmake.
// The {} initializers let designated initializers omit fields without -Wmissing-field-initializers.
struct StaticProject {
    model::Project project{};
    std::vector<cmake::CacheEntry> variables{};  // the options and cache variables, in the order of reading
    FileTexts texts{};
    std::vector<MissingFile> missing_files{};
};

// Reads the project from its root `CMakeLists.txt` through `read_file`, following `add_subdirectory` and
// `include`, reading the `if()` branches that can be decided and marking conditional the targets of the
// others, skipping the bodies of `function`, `macro`, `foreach` and `while`. A file that cannot be read
// is listed as missing; a root that cannot be read gives an error that names it.
std::expected<StaticProject, std::string> read_project_statically(const FileReader& read_file);

// The read-only ProjectSource of the static reader: no build folder.
class StaticProjectSource final : public ProjectSource {
public:
    explicit StaticProjectSource(FileReader read_file);

    [[nodiscard]] std::expected<SourcedProject, std::string> load() const override;

private:
    FileReader read_file_;
};

}  // namespace agentic_cmake::loader
