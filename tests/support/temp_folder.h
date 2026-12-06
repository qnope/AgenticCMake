#pragma once

#include <filesystem>

namespace agentic_cmake::tests {

// The folder of this test process under the system temp folder: every test that writes on disk writes under it.
std::filesystem::path process_temp_folder();

// Removes process_temp_folder() and everything in it: called once, at the end of each test executable.
void remove_process_temp_folder();

} // namespace agentic_cmake::tests
