#include <QApplication>
#include <QSettings>

#include "gui/main_window.h"
#include "gui/theme.h"

int main(int argc, char* argv[]) {
    QApplication application(argc, argv);
    QApplication::setOrganizationName("AgenticCMake");
    QApplication::setApplicationName("Agentic CMake");
    // Fusion before any widget exists, so every widget is created and polished with it.
    QApplication::setStyle(agentic_cmake::gui::application_style());
    agentic_cmake::gui::MainWindow window;
    window.apply_palette(agentic_cmake::gui::startup_palette(QSettings{}));
    window.show();
    return QApplication::exec();
}
