#include <gtest/gtest.h>

#include "test_application.h"

#include <QColor>
#include <QPalette>
#include <QString>

#include <cstdlib>

#include <filesystem>
#include <fstream>
#include <string>

import agentic_cmake.gui.cmake_file_view;

using namespace agentic_cmake::gui;

namespace {

// The widgets need the shared QApplication before any test runs; created in main, after Qt registered its plugins.
struct ApplicationEnvironment : testing::Environment {
    void SetUp() override { test_application(); }
};
[[maybe_unused]] testing::Environment* const application_environment =
    testing::AddGlobalTestEnvironment(new ApplicationEnvironment);

std::string numbered_lines(int count) {
    std::string text;
    for (int line = 1; line <= count; ++line) {
        text += "message(\"line " + std::to_string(line) + "\")\n";
    }
    return text;
}

std::filesystem::path write_file(const std::string& name, const std::string& content) {
    const auto path = std::filesystem::temp_directory_path() / name;
    std::ofstream{path} << content;
    return path;
}

int color_distance(const QColor& a, const QColor& b) {
    return std::abs(a.red() - b.red()) + std::abs(a.green() - b.green()) + std::abs(a.blue() - b.blue());
}

QColor highlight_on(const QColor& base, const QColor& highlight) {
    CMakeFileView view;
    QPalette palette = view.palette();
    palette.setColor(QPalette::Base, base);
    palette.setColor(QPalette::Highlight, highlight);
    view.setPalette(palette);
    view.load_file(write_file("cmake_file_view_color.txt", numbered_lines(5)));
    view.show_line(3);
    return view.highlight_color();
}

}  // namespace

TEST(CMakeFileView, ShowsFileContentReadOnly) {
    const std::string content = "project(demo)\nadd_executable(app main.cpp)\n";
    CMakeFileView view;
    view.load_file(write_file("cmake_file_view_content.txt", content));

    EXPECT_EQ(view.text(), QString::fromStdString(content));
    EXPECT_TRUE(view.is_read_only());
}

TEST(CMakeFileView, FontIsFixedPitch) {
    CMakeFileView view;
    view.load_file(write_file("cmake_file_view_font.txt", "project(demo)\n"));
    EXPECT_TRUE(view.text_font().fixedPitch());
}

TEST(CMakeFileView, GutterGrowsWithLineCount) {
    CMakeFileView small;
    small.load_file(write_file("cmake_file_view_9.txt", numbered_lines(9)));
    CMakeFileView large;
    large.load_file(write_file("cmake_file_view_1000.txt", numbered_lines(1000)));

    EXPECT_GT(small.gutter_width(), 0);
    EXPECT_GT(large.gutter_width(), small.gutter_width());
}

TEST(CMakeFileView, ShowLineScrollsToAndHighlightsLine) {
    CMakeFileView view;
    view.resize(600, 300);
    view.show();
    view.load_file(write_file("cmake_file_view_200.txt", numbered_lines(200)));

    EXPECT_FALSE(view.is_line_visible(150));
    view.show_line(150);

    EXPECT_TRUE(view.is_line_visible(150));
    EXPECT_EQ(view.highlighted_line(), 150);
}

TEST(CMakeFileView, MissingFileShowsErrorWithoutCrash) {
    CMakeFileView view;
    view.load_file("/no/such/dir/CMakeLists.txt");

    EXPECT_FALSE(view.error_message().isEmpty());
    EXPECT_TRUE(view.error_message().contains("CMakeLists.txt"));
    EXPECT_TRUE(view.text().isEmpty());
}

TEST(CMakeFileView, HighlightColorDiffersFromLightBase) {
    const QColor base{Qt::white};
    EXPECT_GE(color_distance(highlight_on(base, QColor{230, 235, 250}), base), 60);
    EXPECT_GE(color_distance(highlight_on(base, QColor{Qt::white}), base), 60);
}

TEST(CMakeFileView, HighlightColorDiffersFromDarkBase) {
    const QColor base{30, 30, 30};
    EXPECT_GE(color_distance(highlight_on(base, QColor{20, 20, 20}), base), 60);
}
