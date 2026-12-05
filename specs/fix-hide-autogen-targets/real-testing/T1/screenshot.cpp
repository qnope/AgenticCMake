// Opens a project in the real main window (configured, or read-only with "readonly") and saves a screenshot.
#include <QApplication>
#include <QTimer>
#include <QPixmap>
#include <QSettings>
#include <iostream>
#include "gui/main_window.h"

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    if (argc < 4) { std::cerr << "usage: screenshot configured|readonly <source> <png> [build]\n"; return 2; }
    agentic_cmake::gui::MainWindow window;
    window.resize(1600, 1000);
    window.show();
    if (std::string{argv[1]} == "configured") {
        window.open_project(argv[2], argc > 4 ? std::optional<std::filesystem::path>{argv[4]} : std::nullopt);
    } else {
        window.open_read_only(QString::fromLocal8Bit(argv[2]) + "/CMakeLists.txt");
    }
    QString png = QString::fromLocal8Bit(argv[3]);
    QTimer::singleShot(15000, [&] {
        window.grab().save(png);
        for (auto* w : QApplication::topLevelWidgets()) {
            if (w != &window && w->isVisible()) { std::cerr << "other window: " << w->windowTitle().toStdString() << "\n"; }
        }
        app.quit();
    });
    return app.exec();
}
