#include <gtest/gtest.h>

#include <QCoreApplication>

// The tests are headless: one QCoreApplication for the whole executable.
int main(int argc, char** argv) {
    testing::InitGoogleTest(&argc, argv);
    QCoreApplication app{argc, argv};
    return RUN_ALL_TESTS();
}
