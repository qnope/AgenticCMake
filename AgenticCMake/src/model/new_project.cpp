#include "model/new_project.h"

#include <algorithm>
#include <cerrno>
#include <fstream>
#include <system_error>

#include <QCoreApplication>
#include <QString>

#include "cmake/call_format.h"

namespace agentic_cmake::model {

namespace {

namespace fs = std::filesystem;

// Every message is translated in the context "NewProject"; its literals are marked with QT_TRANSLATE_NOOP.
constexpr auto Context = "NewProject";

QString from_view(std::string_view text) {
    return QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size()));
}

std::unexpected<std::string> refused(const char* text) {
    return std::unexpected{QCoreApplication::translate(Context, text).toStdString()};
}

// `text` has one %1, replaced by `argument`.
std::unexpected<std::string> refused(const char* text, std::string_view argument) {
    return std::unexpected{QCoreApplication::translate(Context, text).arg(from_view(argument)).toStdString()};
}

std::unexpected<std::string> not_written(const char* text, const fs::path& path, const std::string& reason) {
    return std::unexpected{QCoreApplication::translate(Context, text)
                               .arg(QString::fromStdString(path.string()), QString::fromStdString(reason))
                               .toStdString()};
}

bool allowed_character(char character) {
    return (character >= 'A' && character <= 'Z') || (character >= 'a' && character <= 'z') ||
           (character >= '0' && character <= '9') || character == '_' || character == '-';
}

// The vcpkg port name of the project: lower case, with `-` instead of `_`.
std::string port_name(std::string_view name) {
    std::string port(name);
    std::ranges::transform(port, port.begin(), [](char character) {
        if (character == '_') {
            return '-';
        }
        return (character >= 'A' && character <= 'Z') ? static_cast<char>(character - 'A' + 'a') : character;
    });
    return port;
}

std::string top_level_cmake_lists(std::string_view name) {
    return "cmake_minimum_required(VERSION 4.5)\n"
           "project(" + std::string(name) + " LANGUAGES CXX)\n"
           "\n"
           "add_subdirectory(src)\n";
}

std::string src_cmake_lists(std::string_view name) {
    return cmake::add_call(cmake::AddCallType::Executable, name) + "\n" +
           cmake::target_call("target_sources", name, {.private_values = {"main.cpp"}}) + "\n" +
           cmake::target_call("target_compile_features", name, {.private_values = {"cxx_std_26"}}) + "\n";
}

std::string vcpkg_manifest(std::string_view name) {
    return "{\n"
           "  \"name\": \"" + port_name(name) + "\",\n"
           "  \"version-string\": \"0.1.0\",\n"
           "  \"dependencies\": []\n"
           "}\n";
}

constexpr auto Presets = "{\n"
                         "  \"version\": 6,\n"
                         "  \"configurePresets\": [\n"
                         "    {\n"
                         "      \"name\": \"default\",\n"
                         "      \"binaryDir\": \"${sourceDir}/build\",\n"
                         "      \"toolchainFile\": \"$env{VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake\"\n"
                         "    }\n"
                         "  ]\n"
                         "}\n";

std::expected<void, std::string> write_file(const fs::path& path, const std::string& text) {
    errno = 0;
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    stream << text;
    stream.close();
    if (!stream) {
        // The streams set no error code of their own; the one of the system call that failed, if any.
        const auto reason = errno != 0 ? std::generic_category().message(errno) : std::string("I/O error");
        return not_written(QT_TRANSLATE_NOOP("NewProject", "Cannot write %1: %2"), path, reason);
    }
    return {};
}

}  // namespace

std::vector<NewProjectFile> new_project_files(std::string_view name) {
    return {{.path = "CMakeLists.txt", .text = top_level_cmake_lists(name)},
            {.path = "src/CMakeLists.txt", .text = src_cmake_lists(name)},
            {.path = "src/main.cpp", .text = "int main() { return 0; }\n"},
            {.path = "vcpkg.json", .text = vcpkg_manifest(name)},
            {.path = "CMakePresets.json", .text = Presets}};
}

std::expected<void, std::string> check_new_project(std::string_view name, const fs::path& parent) {
    if (name.empty()) {
        return refused(QT_TRANSLATE_NOOP("NewProject", "The project name is empty."));
    }
    if (!std::ranges::all_of(name, allowed_character)) {
        return refused(QT_TRANSLATE_NOOP("NewProject",
                                         "The project name \"%1\" may only have the characters A-Z, a-z, 0-9, _ "
                                         "and -."),
                       name);
    }
    std::error_code error;
    if (parent.empty() || !fs::is_directory(parent, error)) {
        return refused(QT_TRANSLATE_NOOP("NewProject", "The parent folder \"%1\" does not exist."),
                       parent.string());
    }
    const auto folder = parent / name;
    if (fs::exists(folder, error) && !(fs::is_directory(folder, error) && fs::is_empty(folder, error))) {
        return refused(QT_TRANSLATE_NOOP("NewProject", "The folder \"%1\" already exists and is not empty."),
                       folder.string());
    }
    return {};
}

std::expected<void, std::string> write_new_project(std::string_view name, const fs::path& parent) {
    const auto folder = parent / name;
    std::error_code error;
    fs::create_directories(folder / "src", error);
    if (error) {
        return not_written(QT_TRANSLATE_NOOP("NewProject", "Cannot create the folder %1: %2"), folder / "src",
                           error.message());
    }
    for (const auto& file : new_project_files(name)) {
        if (auto written = write_file(folder / file.path, file.text); !written) {
            return written;
        }
    }
    return {};
}

}  // namespace agentic_cmake::model
