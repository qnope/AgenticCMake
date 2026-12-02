#include <QApplication>
#include <QSettings>

import agentic_cmake.gui.main_window;

int main(int argc, char* argv[]) {
    QApplication application(argc, argv);
    QApplication::setOrganizationName("AgenticCMake");
    QApplication::setApplicationName("Agentic CMake");
    agentic_cmake::gui::MainWindow window;
    window.apply_palette(agentic_cmake::gui::startup_palette(QSettings{}));
    window.show();
    return QApplication::exec();
}
