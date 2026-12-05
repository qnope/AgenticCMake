#include <gtest/gtest.h>

// presets/ works on plain text: the tests need no QCoreApplication.
int main(int argc, char** argv) {
    testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
