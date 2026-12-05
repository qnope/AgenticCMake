#pragma once

#include <expected>
#include <filesystem>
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
// the project the aliases) that the static reader finds in the same source folder.
class CMakeProjectSource final : public ProjectSource {
public:
    CMakeProjectSource(std::filesystem::path source, std::optional<std::filesystem::path> build,
                       std::vector<cmake::CacheEntry> changes, ConfigureRunner run = cmake::run_configure);

    [[nodiscard]] std::expected<SourcedProject, std::string> load() const override;

private:
    std::filesystem::path source_;
    std::optional<std::filesystem::path> build_;
    std::vector<cmake::CacheEntry> changes_;
    ConfigureRunner run_;
};

}  // namespace agentic_cmake::loader
