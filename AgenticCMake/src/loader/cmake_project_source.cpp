#include "loader/cmake_project_source.h"

#include <utility>

#include "loader/file_fetcher.h"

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

}  // namespace

CMakeProjectSource::CMakeProjectSource(std::filesystem::path source, std::optional<std::filesystem::path> build,
                                       std::vector<cmake::CacheEntry> changes, ConfigureRunner run)
    : source_{std::move(source)}, build_{std::move(build)}, changes_{std::move(changes)}, run_{std::move(run)} {}

std::expected<SourcedProject, std::string> CMakeProjectSource::load() const {
    return load_project(source_, build_, changes_, run_).transform([this](LoadedProject loaded) {
        auto texts = read_texts(loaded.project, source_);
        return SourcedProject{.project = std::move(loaded.project),
                              .variables = std::move(loaded.cache),
                              .texts = std::move(texts),
                              .missing_files = {},
                              .build_folder = std::move(loaded.build_folder),
                              .read_only = false};
    });
}

}  // namespace agentic_cmake::loader
