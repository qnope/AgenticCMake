#include <gtest/gtest.h>

import agentic_cmake.qt.widgets;

// The tests are headless: one QCoreApplication, never a QApplication or a widget.
int main(int argc, char** argv) {
    testing::InitGoogleTest(&argc, argv);
    QCoreApplication app{argc, argv};
    return RUN_ALL_TESTS();
}
