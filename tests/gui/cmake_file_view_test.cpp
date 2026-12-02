#include <gtest/gtest.h>

#include <QColor>
#include <QString>

import std;
import agentic_cmake.gui.cmake_file_view;

using namespace agentic_cmake::gui;

namespace {

std::filesystem::path write_file(const std::string& name, const std::string& content) {
    const auto path = std::filesystem::temp_directory_path() / name;
    std::ofstream{path} << content;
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
