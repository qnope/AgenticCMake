#pragma once

#include <QApplication>

// The one QApplication of the widget tests (QT_QPA_PLATFORM=offscreen).
inline QApplication& test_application() {
    static int argc = 1;
    static char name[] = "agentic_cmake_gui_tests";
    static char* argv[] = {name, nullptr};
    static QApplication app{argc, argv};
    return app;
}
