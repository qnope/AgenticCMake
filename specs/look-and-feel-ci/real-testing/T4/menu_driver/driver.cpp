#include <QApplication>
#include <QSettings>
#include <QMenu>
#include <QMenuBar>
#include <QAction>
#include <QActionGroup>
#include <QTimer>
#include <cstdio>
import agentic_cmake.gui.main_window;
template <class W> static void dump(W& w, const char* tag) {
    for (QAction* m : w.menuBar()->actions()) {
        if (!m->menu()) continue;
        for (QAction* a : m->menu()->actions()) {
            if (!a->menu()) continue;
            std::printf("[%s] menu '%s' > '%s'\n", tag, qPrintable(m->text()), qPrintable(a->text()));
            for (QAction* t : a->menu()->actions())
                std::printf("   '%s' checkable=%d checked=%d exclusive=%d\n", qPrintable(t->text()), t->isCheckable(), t->isChecked(),
                            t->actionGroup() ? t->actionGroup()->isExclusive() : -1);
        }
    }
    std::printf("[%s] saved appearance.theme=%s\n", tag, qPrintable(QSettings{}.value("appearance.theme", "<none>").toString()));
}
int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setOrganizationName("AgenticCMake");
    QApplication::setApplicationName("Agentic CMake");
    agentic_cmake::gui::MainWindow w;
    w.apply_palette(agentic_cmake::gui::startup_palette(QSettings{}));
    w.show();
    const QString out = argv[1];
    QTimer::singleShot(1500, [&] {
        dump(w, "start"); w.grab().save(out + "/drv_0_start.png");
        QAction* theme = nullptr;
        for (QAction* m : w.menuBar()->actions()) if (m->menu()) for (QAction* a : m->menu()->actions()) if (a->menu()) theme = a;
        int i = 1;
        for (const char* name : {"Light", "High", "Dark"}) {
            for (QAction* t : theme->menu()->actions()) if (t->text().contains(name)) t->trigger();
            QApplication::processEvents();
            dump(w, name); w.grab().save(out + QString("/drv_%1_%2.png").arg(i++).arg(name));
        }
        for (QAction* t : theme->menu()->actions()) if (t->text().contains("Light")) t->trigger();
        QApplication::processEvents(); dump(w, "final-light");
        app.quit();
    });
    return app.exec();
}
