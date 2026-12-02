#pragma once

#include <QApplication>

// The one QApplication of the widget tests, owned by main() in main.cpp
// so that it is destroyed before static destruction.
inline QApplication& test_application() {
    return *static_cast<QApplication*>(QCoreApplication::instance());
}
