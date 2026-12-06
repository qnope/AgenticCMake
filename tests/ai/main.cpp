#include <gtest/gtest.h>

#include "temp_folder.h"

#include <QCoreApplication>

// The tests are headless: one QCoreApplication for the whole executable.
int main(int argc, char** argv) {
    testing::InitGoogleTest(&argc, argv);
    QCoreApplication app{argc, argv};
    const int result = RUN_ALL_TESTS();
    agentic_cmake::tests::remove_process_temp_folder();
    return result;
}
