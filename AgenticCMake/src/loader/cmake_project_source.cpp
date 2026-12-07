#include "loader/cmake_project_source.h"

#include <utility>

#include "loader/declared_settings.h"
#include "loader/file_fetcher.h"
#include "loader/static_fallback_source.h"
#include "loader/static_reader.h"

namespace agentic_cmake::loader {

namespace {

// The CMakeLists.txt of each directory and the file that defines each target, relative to the source.
std::vector<std::string> project_files(const model::Project& project) {
    std::vector<std::string> files;
    for (const auto& directory : project.directories()) {
        files.push_back((std::filesystem::path{directory.source_path} / "CMakeLists.txt").lexically_normal().generic_string());
    }
    for (const auto& target : project.targets()) {
        if (!target.definition_file.empty()) {
            files.push_back(std::filesystem::path{target.definition_file}.lexically_normal().generic_string());
        }
    }
    return files;
}

// The texts of the files of the project that can be read under `source`.
FileTexts read_texts(const model::Project& project, const std::filesystem::path& source) {
    const auto read = local_file_reader(source);
    FileTexts texts;
    for (const auto& file : project_files(project)) {
        if (auto text = read(file)) {
            texts.insert_or_assign(file, std::move(*text));
        }
    }
    return texts;
}

// The project loaded by cmake with the declared settings, the AUTO* states and the aliases that the static
// reader finds in `source`; unchanged when the static read fails.
model::Project with_static_read(const model::Project& loaded, const std::filesystem::path& source) {
    const auto read = read_project_statically(local_file_reader(source));
    return read ? with_declared_settings(loaded, read->project) : loaded;
}

}  // namespace

CMakeProjectSource::CMakeProjectSource(std::filesystem::path source, std::optional<std::filesystem::path> build,
                                       std::vector<cmake::CacheEntry> changes, ConfigureRunner run)
    : source_{source},
      load_{[source, build = std::move(build), changes = std::move(changes), run = std::move(run)] {
          return load_project(source, build, changes, run);
      }} {}

CMakeProjectSource::CMakeProjectSource(std::filesystem::path source, ProjectLoad load)
    : source_{std::move(source)}, load_{std::move(load)} {}

// A failed configure falls back to the static read of the source folder.
std::expected<SourcedProject, LoadError> CMakeProjectSource::load() const {
    auto loaded = load_();
    if (!loaded) {
        if (const auto& failed = loaded.error().configure) {
            return read_after_failed_configure(local_file_reader(source_), *failed);
        }
        return std::unexpected{LoadError{.message = std::move(loaded.error().message)}};
    }
    auto project = with_static_read(loaded->project, source_);
    auto texts = read_texts(project, source_);
    return SourcedProject{.project = std::move(project),
                          .variables = std::move(loaded->cache),
                          .texts = std::move(texts),
                          .missing_files = {},
                          .build_folder = std::move(loaded->build_folder),
                          .read_only = false,
                          .output = std::move(loaded->output)};
}

}  // namespace agentic_cmake::loader
