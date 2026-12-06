#include "temp_folder.h"

#include <gtest/gtest.h>

#include <QCoreApplication>

#include <filesystem>
#include <fstream>
#include <string>

using agentic_cmake::tests::process_temp_folder;

// Two test executables that run at the same time, from two worktrees, never write in the same folder.
TEST(ProcessTempFolder, IsAFolderOfTheSystemTempFolderNamedAfterTheProcessId) {
    const auto folder = process_temp_folder();
    const auto pid = std::to_string(QCoreApplication::applicationPid());

    // Compared as a whole path: the system temp folder may end with a separator (macOS), so parent_path() would
    // not give it back as it is.
    EXPECT_EQ(folder, std::filesystem::temp_directory_path() / ("agentic_cmake_" + pid));
}

// The folders of the test processes do not pile up in the system temp folder.
TEST(ProcessTempFolderDisk, RemoveProcessTempFolderRemovesTheFolderAndItsFiles) {
    const auto folder = process_temp_folder() / "temp_folder_test" / "remove";
    std::filesystem::create_directories(folder);
    std::ofstream{folder / "file.txt"} << "content";

    agentic_cmake::tests::remove_process_temp_folder();

    EXPECT_FALSE(std::filesystem::exists(process_temp_folder()));
}
