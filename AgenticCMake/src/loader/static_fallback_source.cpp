#include "loader/static_fallback_source.h"

#include <string>
#include <utility>

#include "loader/static_reader.h"

namespace agentic_cmake::loader {

std::expected<SourcedProject, LoadError> read_after_failed_configure(const FileReader& read_file,
                                                                     const FailedConfigure& failed) {
    return read_project_statically(read_file)
        .transform([&failed](StaticProject read) {
            return SourcedProject{.project = std::move(read.project),
                                  .variables = std::move(read.variables),
                                  .texts = std::move(read.texts),
                                  .missing_files = std::move(read.missing_files),
                                  .build_folder = failed.build_folder,
                                  .read_only = false,
                                  .output = failed.output,
                                  .configure_failed = true};
        })
        .transform_error([&failed](std::string error) {
            return LoadError{.message = std::move(error), .output = failed.output};
        });
}

}  // namespace agentic_cmake::loader
