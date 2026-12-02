#include <QApplication>
#include <QFontInfo>
#include <QPixmap>
#include <QTimer>
#include <cstdio>
#include <fstream>
import agentic_cmake.gui.cmake_file_view;
using agentic_cmake::gui::CMakeFileView;
int main(int argc, char** argv) {
    QApplication app{argc, argv};
    std::string out = argv[1];
    { std::ofstream f{out + "/CMakeLists.txt"};
      f << "cmake_minimum_required(VERSION 4.5)\n# A test project\nproject(Demo LANGUAGES CXX)\n";
      for (int i = 4; i <= 200; ++i) {
        if (i == 150) f << "add_library(lib150 STATIC \"src/line150.cpp\") # line 150 here\n";
        else if (i % 4 == 0) f << "set(VAR" << i << " \"value # not comment ${CMAKE_SOURCE_DIR}\")\n";
        else if (i % 4 == 1) f << "target_link_libraries(t" << i << " PRIVATE ${DEP_" << i << "})\n";
        else if (i % 4 == 2) f << "# comment on line " << i << "\n";
        else f << "message(STATUS \"hello " << i << "\")\n";
      } }
    CMakeFileView view; view.resize(800, 500); view.show();
    view.load_file(out + "/CMakeLists.txt");
    view.show_line(150);
    QTimer::singleShot(500, [&] {
      std::printf("readonly=%d fixedPitchInfo=%d family=%s lines=%lld visible150=%d highlighted=%d gutter=%d\n",
        view.is_read_only(), QFontInfo{view.text_font()}.fixedPitch(), qPrintable(view.text_font().family()),
        (long long)view.text().count('\n'), view.is_line_visible(150), view.highlighted_line(), view.gutter_width());
      view.grab().save(QString::fromStdString(out + "/view_line150.bmp"), "BMP") ? (void)0 : (void)std::printf("save failed\n");
      CMakeFileView top; top.resize(800, 300); top.show();
      top.load_file(out + "/CMakeLists.txt");
      QApplication::processEvents();
      top.grab().save(QString::fromStdString(out + "/view_top.bmp"), "BMP") ? (void)0 : (void)std::printf("save failed\n");
      CMakeFileView miss; miss.resize(600, 200); miss.show();
      miss.load_file(out + "/does_not_exist.txt");
      QApplication::processEvents();
      std::printf("missing error=%s\n", qPrintable(miss.error_message()));
      miss.grab().save(QString::fromStdString(out + "/view_missing.bmp"), "BMP") ? (void)0 : (void)std::printf("save failed\n");
      app.quit(); });
    return app.exec();
}
