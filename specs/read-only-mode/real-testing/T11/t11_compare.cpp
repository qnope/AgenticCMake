// Compares load_text with load_file on the same three-line text, with and without a final newline.
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QPlainTextEdit>
#include <cstdio>
#include "gui/cmake_file_view.h"
using namespace agentic_cmake::gui;
int main(int argc, char** argv) {
    QApplication app{argc, argv};
    const QString out = QString::fromLocal8Bit(argv[1]);
    const QString lines = QStringLiteral("project(demo)\nadd_library(core STATIC core.cpp)\nadd_executable(app main.cpp)");
    for (const bool final_newline : {false, true}) {
        const QString text = final_newline ? lines + "\n" : lines;
        const QString tag = final_newline ? "with_newline" : "no_newline";
        const QString disk = QDir::tempPath() + "/t11_" + tag + "/CMakeLists.txt";
        QDir{}.mkpath(QDir::tempPath() + "/t11_" + tag);
        QFile f{disk}; f.open(QIODevice::WriteOnly); f.write(text.toUtf8()); f.close();
        CMakeFileView a, b;
        a.resize(500, 140); b.resize(500, 140);
        a.load_text("lib/CMakeLists.txt", text); a.show_lines(2, 2);
        b.load_file(disk.toStdString()); b.show_lines(2, 2);
        a.show(); b.show(); app.processEvents();
        a.grab().save(out + "/compare_load_text_" + tag + ".png");
        b.grab().save(out + "/compare_load_file_" + tag + ".png");
        std::printf("%s: load_text blocks=%d load_file blocks=%d same_text=%d\n", qPrintable(tag),
                    a.findChild<QPlainTextEdit*>()->blockCount(), b.findChild<QPlainTextEdit*>()->blockCount(),
                    a.findChild<QPlainTextEdit*>()->toPlainText() == b.findChild<QPlainTextEdit*>()->toPlainText());
    }
}
