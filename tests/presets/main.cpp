#include <gtest/gtest.h>

#include "temp_folder.h"

// presets/ works on plain text: the tests need no QCoreApplication.
int main(int argc, char** argv) {
    testing::InitGoogleTest(&argc, argv);
    const int result = RUN_ALL_TESTS();
    agentic_cmake::tests::remove_process_temp_folder();
    return result;
}
