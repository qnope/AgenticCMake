// Baseline: plain QApplication + QMainWindow with no Agentic CMake code, quit after 4 s, same sanitizer flags.
// Tells whether the LeakSanitizer report at exit comes from the app or from the system (libdbus thread).
#include <QApplication>
#include <QMainWindow>
#include <QTimer>
int main(int argc, char** argv) {
    QApplication app(argc, argv);
    QMainWindow w;
    w.show();
    QTimer::singleShot(4000, &app, &QApplication::quit);
    return QApplication::exec();
}
