#pragma once

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <QString>

#include "loader/file_fetcher.h"
#include "loader/project_source.h"
#include "model/project.h"

namespace agentic_cmake::gui {

// Where the CMakeLists view shows a file of a project, configured or read-only, and how a read-only project
// is opened.

// The lines of a file to show in the CMakeLists view; a first line 0 shows the file from its top.
struct FileLocation {
    std::filesystem::path file;
    int first_line = 0;
    int last_line = 0;
    friend bool operator==(const FileLocation&, const FileLocation&) = default;
};

// The CMakeLists.txt of a directory of the project, from its top.
FileLocation directory_location(const std::filesystem::path& source, const std::string& directory);

// Reads the text of a file.
using FileReader = std::function<std::string(const std::filesystem::path&)>;

// The lines of the call that defines the target, read with `read`; no line when the loader knows none,
// nothing for an unknown target.
std::optional<FileLocation> definition_location(const model::Project& project, const std::filesystem::path& source,
                                                const std::string& name, const FileReader& read);

// The window title of a project opened read-only from a local path or a URL.
QString read_only_title(const QString& location);

// The name of the root row of a read-only project: the folder of a local CMakeLists.txt; for a URL its last
// folder, the repository for a GitHub URL that names no subfolder (https://github.com/o/r/tree/b -> r), its host
// with its port when it names no folder (http://127.0.0.1:8765/ -> 127.0.0.1:8765); never empty: the whole
// location when it has none of these.
std::string read_only_project_name(const QString& location);

enum class ReaderKind { Local, Http };

// How the files of a read-only project are read: from a local folder, or over HTTP next to a root URL.
struct ReaderChoice {
    ReaderKind kind = ReaderKind::Local;
    std::string root;
    friend bool operator==(const ReaderChoice&, const ReaderChoice&) = default;
};

// An http(s) URL is read over HTTP from its root CMakeLists.txt, a local CMakeLists.txt from its folder.
ReaderChoice reader_choice(const QString& location);

loader::FileReader make_reader(const ReaderChoice& choice);

// The warning that lists each file that could not be read with its error; empty when none is missing.
QString missing_files_text(const std::vector<loader::MissingFile>& missing_files);

// The source of a read-only project: the static reader on `read_file`, no cmake.
std::unique_ptr<loader::ProjectSource> read_only_source(loader::FileReader read_file);

// The CMakeLists.txt of a directory of a read-only project, relative to its root, from its top.
FileLocation read_only_directory_location(const std::string& directory);

// The text read for `file`, relative to the root; empty when it was not read.
std::string read_only_text(const loader::FileTexts& texts, const std::filesystem::path& file);

// The lines of the call that defines the target in the texts read, relative to the root.
std::optional<FileLocation> read_only_definition_location(const model::Project& project,
                                                          const loader::FileTexts& texts, const std::string& name);

}  // namespace agentic_cmake::gui
