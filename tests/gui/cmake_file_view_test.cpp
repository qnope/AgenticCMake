#include <cstdint>

#include <gtest/gtest.h>

#include "temp_folder.h"
#include "gui/cmake_file_view.h"
#include "gui/palette.h"

using namespace agentic_cmake::gui;

namespace {

std::filesystem::path write_file(const std::string& name, const std::string& content) {
    const auto path = agentic_cmake::tests::process_temp_folder() / "cmake_file_view" / name;
    std::filesystem::create_directories(path.parent_path());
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

TEST(CMakeFileView, HighlightColorDiffersFromTheBaseOfEachPalette) {
    for (const auto& palette : built_in_palettes()) {
        const QColor base{palette.base.red, palette.base.green, palette.base.blue};
        EXPECT_GE(color_distance(line_highlight_color(palette), base), 60) << palette.id;
    }
}

TEST(CMakeFileView, TextStaysReadableOnTheHighlightOfEachPalette) {
    for (const auto& palette : built_in_palettes()) {
        const auto highlight = line_highlight_color(palette);
        const Color color{.red = static_cast<std::uint8_t>(highlight.red()),
                          .green = static_cast<std::uint8_t>(highlight.green()),
                          .blue = static_cast<std::uint8_t>(highlight.blue())};
        EXPECT_GE(contrast_ratio(color, palette.text), 4.5) << palette.id;
    }
}

TEST(CMakeFileView, LineNumbersAreReadableOnTheGutterOfEachPalette) {
    for (const auto& palette : built_in_palettes()) {
        EXPECT_GE(contrast_ratio(line_number_color(palette), gutter_color(palette)), 4.5) << palette.id;
    }
}

TEST(CMakeFileView, GutterTakesItsColorsFromThePalette) {
    const auto dark = palette_by_id("dark");
    const auto light = palette_by_id("light");
    EXPECT_NE(line_number_color(dark), line_number_color(light));
    EXPECT_NE(gutter_color(dark), gutter_color(light));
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
