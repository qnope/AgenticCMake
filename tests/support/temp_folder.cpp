#include "temp_folder.h"

#include <QCoreApplication>

#include <string>

namespace agentic_cmake::tests {

std::filesystem::path process_temp_folder() {
    return std::filesystem::temp_directory_path() / ("agentic_cmake_" + std::to_string(QCoreApplication::applicationPid()));
}

void remove_process_temp_folder() {
    std::error_code ignored;
    std::filesystem::remove_all(process_temp_folder(), ignored);
}

} // namespace agentic_cmake::tests
