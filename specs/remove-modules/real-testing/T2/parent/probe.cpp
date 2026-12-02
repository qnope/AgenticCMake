#include <QApplication>
#include <QSettings>
#include <QAction>
#include <QDockWidget>
#include <QTimer>
#include <cstdio>
#include "gui/main_window.h"
using namespace agentic_cmake::gui;
int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QSettings s("/tmp/none.ini", QSettings::IniFormat); // unused
    QSettings saved(QString(argv[1]) + "/saved.ini", QSettings::IniFormat);
    saved.setValue("appearance/theme", "light");
    MainWindow w;
    w.apply_palette(startup_palette(saved));
    w.resize(1400, 900); w.show();
    QTimer::singleShot(800, [&] {
        std::printf("startup palette: %s window bg: %s\n", std::string(startup_palette(saved).id).c_str(),
            qPrintable(w.palette().window().color().name()));
        for (auto* d : w.findChildren<QDockWidget*>()) std::printf("dock: %s\n", qPrintable(d->windowTitle()));
        w.grab().save(QString(argv[1]) + "/01_light.png");
        for (const char* name : {"Dark", "High contrast", "Light"}) {
            for (auto* a : w.findChildren<QAction*>())
                if (a->text().remove('&') == name) { a->trigger(); std::printf("triggered %s checked=%d\n", name, a->isChecked()); }
            QCoreApplication::processEvents();
            std::printf("  window bg: %s\n", qPrintable(w.palette().window().color().name()));
            w.grab().save(QString(argv[1]) + "/02_" + QString(name).replace(' ', '_') + ".png");
        }
        app.quit();
    });
    return app.exec();
}
