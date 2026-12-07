#pragma once

#include <expected>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "cmake/cmake_cache.h"
#include "cmake/configure_runner.h"
#include "loader/project_loader.h"
#include "loader/project_source.h"

namespace agentic_cmake::loader {

// The ProjectSource that configures the project with cmake, as load_project does, then reads the
// CMake files of its directories and targets from disk, and gives each target the declared settings (and
// the project the aliases) that the static reader finds in the same source folder. When the configure itself
// fails, the project is the one of the static reader, editable (read_after_failed_configure).
class CMakeProjectSource final : public ProjectSource {
public:
    CMakeProjectSource(std::filesystem::path source, std::optional<std::filesystem::path> build,
                       std::vector<cmake::CacheEntry> changes, ConfigureRunner run = cmake::run_configure);

    // Configures and reads the project with `load`, such as load_project with a configure preset.
    using ProjectLoad = std::function<LoadOutcome()>;
    CMakeProjectSource(std::filesystem::path source, ProjectLoad load);

    [[nodiscard]] std::expected<SourcedProject, LoadError> load() const override;

private:
    std::filesystem::path source_;
    ProjectLoad load_;
};

}  // namespace agentic_cmake::loader
