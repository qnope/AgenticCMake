// Real test of B22/A1: a CMakeFileView given a text under a name, then show_lines(2, 2).
#include <QApplication>
#include <QLabel>
#include <QPlainTextEdit>
#include <QTextBlock>
#include <cstdio>
#include "gui/cmake_file_view.h"

using namespace agentic_cmake::gui;

int main(int argc, char** argv) {
    QApplication app{argc, argv};
    const QString out = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QStringLiteral(".");
    const QString text = QStringLiteral(
        "add_library(core STATIC core.cpp)  # the core\n"
        "target_link_libraries(core PUBLIC \"Foo::Foo\" ${EXTRA})\n"
        "set_target_properties(core PROPERTIES OUTPUT_NAME core)\n");
    // The name is a path that does not exist on disk: nothing must be read.
    CMakeFileView view;
    view.resize(700, 220);
    view.load_text(QStringLiteral("lib/CMakeLists.txt"), text);
    view.show();
    app.processEvents();
    view.grab().save(out + "/after_load_text.png");
    view.show_lines(2, 2);
    app.processEvents();
    view.grab().save(out + "/after_show_lines_2_2.png");

    auto* edit = view.findChild<QPlainTextEdit*>();
    std::printf("blockCount=%d\n", edit->blockCount());
    std::printf("text_equal=%d\n", edit->toPlainText() == QString{text}.chopped(0) ? 1 : 0);
    std::printf("plain=[%s]\n", qPrintable(edit->toPlainText()));
    const auto sels = edit->extraSelections();
    std::printf("selections=%lld\n", static_cast<long long>(sels.size()));
    for (const auto& s : sels) std::printf("selection block=%d text=[%s]\n", s.cursor.block().blockNumber() + 1, qPrintable(s.cursor.block().text()));
    for (auto* l : view.findChildren<QLabel*>()) std::printf("label visible=%d text=[%s]\n", l->isVisible(), qPrintable(l->text()));

    // Name kept / pure function equals read_cmake_file on a CRLF file.
    const FileText ft = cmake_file_text(QStringLiteral("lib/CMakeLists.txt"), QStringLiteral("a()\r\nb()\r\n"));
    std::printf("ft.name=[%s] error_empty=%d text=[%s]\n", qPrintable(ft.name), ft.error.isEmpty(), qPrintable(QString{ft.text}.replace("\n", "\\n")));

    // Then a missing disk file through load_file, then load_text again: error label must go away.
    view.load_file("/nonexistent/CMakeLists.txt");
    app.processEvents();
    view.grab().save(out + "/load_file_missing.png");
    view.load_text(QStringLiteral("lib/CMakeLists.txt"), text);
    app.processEvents();
    view.grab().save(out + "/load_text_after_error.png");
    for (auto* l : view.findChildren<QLabel*>()) std::printf("after reload label visible=%d text=[%s]\n", l->isVisible(), qPrintable(l->text()));
    return 0;
}
