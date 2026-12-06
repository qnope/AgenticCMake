#pragma once

#include <expected>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <QMessageBox>
#include <QString>

#include "cmake/cmake_cache.h"
#include "cmake/cmake_messages.h"
#include "cmake/configure_command.h"
#include "loader/project_source.h"
#include "tool/project_tools.h"

namespace agentic_cmake::gui {

// What a ProjectSource gives: the project, or why it cannot be read.
using LoadResult = std::expected<loader::SourcedProject, loader::LoadError>;

// The box that asks to confirm Clean configuration.
struct CleanConfirmation {
    QString title;
    QString text;
    QMessageBox::StandardButtons buttons;
    QMessageBox::StandardButton default_button = QMessageBox::Cancel;
};

// The confirmation of Clean configuration: it names the build folder to delete; Cancel is its default button.
CleanConfirmation clean_confirmation(const std::filesystem::path& build);

// Removes the build folder `build` of the source folder `source` (cmake::clean_build_folder), or says why not.
using BuildCleaner =
    std::function<std::expected<void, std::string>(const std::filesystem::path&, const std::filesystem::path&)>;

// Clean configuration once confirmed: cleans `build` then calls `configure`; a refused clean configures nothing
// and gives its error as an Error problem without location.
std::optional<cmake::CMakeMessage> clean_configuration(const std::filesystem::path& build,
                                                       const std::filesystem::path& source,
                                                       const BuildCleaner& clean,
                                                       const std::function<void()>& configure);

// What the window shows once a load ended: whether the project of the result replaces the one shown, the
// problems of the panel "Configuration and output", whether the panel is raised on its Problems tab, the
// message of the status bar (empty for none), whether a box tells the error, and whether a box lists the files
// that could not be read.
struct LoadOutcome {
    bool shows_project = false;
    std::vector<cmake::CMakeMessage> problems{};
    bool raise_problems = false;
    QString status{};
    bool error_box = false;
    bool missing_files_box = false;
};

// A loaded project shows the messages of its cmake output, raised when its configure failed, then each file that
// could not be read as a Warning without location; its configure succeeded, these files are listed in a box instead.
// A load error shows its error then the messages of the cmake output, raised; a load error where cmake did not run
// is told in a box.
LoadOutcome load_outcome(const LoadResult& result);

// The pending variable changes stay when the load fails or when its configure failed.
bool keeps_pending_changes(const LoadResult& result);

// The cache entries the tools and the Variables panel get after a load: those of the result, except after a
// reconfigure whose configure failed, which keeps `previous` so that the pending changes stay pending.
std::vector<cmake::CacheEntry> shown_entries(tool::LoadKind kind, const LoadResult& result,
                                             const std::vector<cmake::CacheEntry>& previous);

// The command line the Log tab shows for a configure: `cmake --preset <preset>`, else the configure of the build
// folder with the changes, else the configure of the source folder into `<source>/build`.
cmake::ConfigureCommand logged_configure(const std::filesystem::path& source,
                                         const std::optional<std::filesystem::path>& build,
                                         const std::vector<cmake::CacheEntry>& changes,
                                         const std::optional<std::string>& preset);

}  // namespace agentic_cmake::gui
