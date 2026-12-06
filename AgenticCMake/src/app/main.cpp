#include <QApplication>
#include <QSettings>

#include "gui/app_icon.h"
#include "gui/main_window.h"

int main(int argc, char* argv[]) {
    QApplication application(argc, argv);
    QApplication::setOrganizationName("AgenticCMake");
    QApplication::setApplicationName("Agentic CMake");
    QApplication::setWindowIcon(agentic_cmake::gui::app_icon());
    agentic_cmake::gui::MainWindow window;
    window.apply_palette(agentic_cmake::gui::startup_palette(QSettings{}));
    window.show();
    return QApplication::exec();
}
