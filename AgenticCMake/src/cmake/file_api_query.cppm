module;

#include <expected>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>

export module agentic_cmake.cmake.file_api_query;

export namespace agentic_cmake::cmake {

// Writes the stateful File API query of Agentic CMake, requesting codemodel version 2, in a build folder.
std::expected<void, std::string> write_file_api_query(const std::filesystem::path& build) {
    const auto folder = build / ".cmake/api/v1/query/client-agentic-cmake";
    std::error_code error;
    std::filesystem::create_directories(folder, error);
    const auto file = folder / "query.json";
    std::ofstream stream(file, std::ios::trunc);
    if (error || !stream) {
        return std::unexpected("Cannot write the File API query " + file.string());
    }
    stream << R"({"requests": [{"kind": "codemodel", "version": 2}]})" << '\n';
    if (!stream.flush()) {
        return std::unexpected("Cannot write the File API query " + file.string());
    }
    return {};
}

}  // namespace agentic_cmake::cmake
