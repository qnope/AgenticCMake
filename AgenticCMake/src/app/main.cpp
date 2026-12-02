#include <QApplication>

import agentic_cmake.gui.main_window;

int main(int argc, char* argv[]) {
    QApplication application(argc, argv);
    agentic_cmake::gui::MainWindow window;
    window.show();
    return QApplication::exec();
}
