#pragma once

#include <expected>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "model/fwd_decls.h"

namespace agentic_cmake::model {

// A file of a new project: its path relative to the project folder, and its text.
struct NewProjectFile {
    std::filesystem::path path{};
    std::string text{};

    friend bool operator==(const NewProjectFile&, const NewProjectFile&) = default;
};

// The files of the new project `name`: the top-level CMakeLists.txt, src/CMakeLists.txt with one
// executable, src/main.cpp, vcpkg.json and CMakePresets.json, in this order.
std::vector<NewProjectFile> new_project_files(std::string_view name);

// Accepts a name made of `A-Z a-z 0-9 _ -` only, in an existing parent folder where `<parent>/<name>`
// does not exist or is an empty folder; otherwise the message says why the project cannot be created.
std::expected<void, std::string> check_new_project(std::string_view name, const std::filesystem::path& parent);

// Writes the files of the new project `name` in `<parent>/<name>`, or says which one cannot be written.
std::expected<void, std::string> write_new_project(std::string_view name, const std::filesystem::path& parent);

}  // namespace agentic_cmake::model
