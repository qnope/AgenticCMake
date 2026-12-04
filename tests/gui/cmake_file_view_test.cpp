#include <gtest/gtest.h>

#include "gui/cmake_file_view.h"

using namespace agentic_cmake::gui;

namespace {

std::filesystem::path write_file(const std::string& name, const std::string& content) {
    const auto path = std::filesystem::temp_directory_path() / name;
    std::ofstream{path, std::ios::binary} << content;
    return path;
}

int color_distance(const QColor& a, const QColor& b) {
    return std::abs(a.red() - b.red()) + std::abs(a.green() - b.green()) + std::abs(a.blue() - b.blue());
}

}  // namespace

TEST(CMakeFileView, ReadsTheFileContent) {
    const std::string content = "project(demo)\nadd_executable(app main.cpp)\n";
    const auto file = read_cmake_file(write_file("cmake_file_view_content.txt", content));
    EXPECT_EQ(file.text, QString::fromStdString(content));
    EXPECT_TRUE(file.error.isEmpty());
}

TEST(CMakeFileView, MissingFileGivesAnErrorNamingIt) {
    const auto file = read_cmake_file("/no/such/dir/CMakeLists.txt");
    EXPECT_TRUE(file.error.contains("CMakeLists.txt"));
    EXPECT_TRUE(file.text.isEmpty());
}

TEST(CMakeFileView, GutterDigitsGrowWithLineCount) {
    EXPECT_EQ(line_number_digits(0), 1);
    EXPECT_EQ(line_number_digits(9), 1);
    EXPECT_EQ(line_number_digits(10), 2);
    EXPECT_EQ(line_number_digits(1000), 4);
}

TEST(CMakeFileView, HighlightColorDiffersFromLightBase) {
    const QColor base{Qt::white};
    EXPECT_GE(color_distance(line_highlight_color(base), base), 60);
    EXPECT_GE(color_distance(line_highlight_color(QColor{230, 235, 250}), QColor{230, 235, 250}), 60);
}

TEST(CMakeFileView, HighlightColorDiffersFromDarkBase) {
    const QColor base{30, 30, 30};
    EXPECT_GE(color_distance(line_highlight_color(base), base), 60);
}

TEST(CMakeFileView, TextGivesTheSameFileTextAsAFileWithThisText) {
    const std::string content = "project(demo)\r\nadd_subdirectory(lib)\r\nadd_executable(app main.cpp)\r\n";
    const auto path = write_file("cmake_file_view_same_as_file.txt", content);
    const auto from_text = cmake_file_text(QString::fromStdString(path.string()), QString::fromStdString(content));
    EXPECT_EQ(from_text, read_cmake_file(path));
}

TEST(CMakeFileView, TextKeepsItsNameAndReadsNoFile) {
    const QString text = "add_library(core STATIC core.cpp)\ntarget_link_libraries(core PRIVATE m)\ninstall()\n";
    const auto file = cmake_file_text("lib/CMakeLists.txt", text);
    EXPECT_EQ(file.name, "lib/CMakeLists.txt");
    EXPECT_EQ(file.text, text);
    EXPECT_TRUE(file.error.isEmpty());
}
