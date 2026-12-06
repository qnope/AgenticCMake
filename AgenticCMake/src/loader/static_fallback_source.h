#pragma once

#include <expected>

#include "loader/file_fetcher.h"
#include "loader/project_loader.h"
#include "loader/project_source.h"

namespace agentic_cmake::loader {

// The project of a local source folder whose configure `failed`, read by the static reader through `read_file`:
// editable, with the build folder that cmake was given and its whole output, marked "configure failed"; else
// the error of the static read, with that output.
std::expected<SourcedProject, LoadError> read_after_failed_configure(const FileReader& read_file,
                                                                     const FailedConfigure& failed);

}  // namespace agentic_cmake::loader
