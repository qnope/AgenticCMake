#pragma once

#include <chrono>
#include <expected>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>

namespace agentic_cmake::loader {

// Reads a file of a project: a path relative to the project root gives the text of the file, or an
// error that names the file.
using FileReader = std::function<std::expected<std::string, std::string>(std::string_view relative_path)>;

// A reader of the files under the local folder `root`.
FileReader local_file_reader(std::filesystem::path root);

// A reader of the files next to the root CMakeLists.txt at `root_url`, downloaded over HTTP. A download
// that takes longer than `timeout` fails. It runs a local event loop, in the thread that calls it.
FileReader http_file_reader(std::string root_url, std::chrono::milliseconds timeout = std::chrono::seconds{30});

}  // namespace agentic_cmake::loader
