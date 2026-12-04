// Real-use check of quitting: builds the window exactly as app/main.cpp does, optionally opens a project,
// then triggers the File > Quit action (what a user does with Ctrl+Q) and lets the window be destroyed.
#include <QAction>
#include <QApplication>
#include <QTimer>
#include <QtTest/QtTest>
#include <iostream>
#include "gui/main_window.h"
using namespace agentic_cmake;
int main(int argc, char** argv) {
    QApplication app(argc, argv);
    gui::MainWindow window;
    window.show();
    if (argc > 1) window.open_project(argv[1], std::nullopt);
    QTimer::singleShot(4000, [&] {
        auto* quit = window.findChild<QAction*>("action_quit");
        std::cout << "quit action " << (quit ? "found" : "missing") << std::endl;
        if (quit) quit->trigger(); else app.quit();
    });
    int r = QApplication::exec();
    std::cout << "event loop returned " << r << ", destroying the window" << std::endl;
    return r;
}
