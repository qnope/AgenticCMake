#include <gtest/gtest.h>

#include "gui/palette.h"
#include "gui/theme.h"

using agentic_cmake::gui::built_in_palettes;
using agentic_cmake::gui::palette_by_id;
using agentic_cmake::gui::to_qpalette;
using agentic_cmake::gui::to_stylesheet;
using agentic_cmake::gui::application_style;

namespace {

QString color_name(const QPalette& palette, QPalette::ColorGroup group, QPalette::ColorRole role) {
    return palette.color(group, role).name();
}

QString active(const QPalette& palette, QPalette::ColorRole role) {
    return color_name(palette, QPalette::Active, role);
}

QString hex_name(agentic_cmake::gui::Color color) {
    return QString::asprintf("#%02x%02x%02x", color.red, color.green, color.blue);
}

// The text of the stylesheet rule that starts with the selector, or empty.
QString rule_of(const QString& sheet, const QString& selector) {
    const auto start = sheet.indexOf(QString("%1 {").arg(selector));
    return start < 0 ? QString() : sheet.mid(start, sheet.indexOf('}', start) - start);
}

bool has_property(const QString& rule, const char* property, agentic_cmake::gui::Color color) {
    return rule.contains(QString("%1: %2").arg(property, hex_name(color)));
}

}  // namespace

TEST(Theme, DarkQPaletteHasThePaletteColors) {
    const QPalette palette = to_qpalette(palette_by_id("dark"));
    EXPECT_EQ(active(palette, QPalette::Window), QString("#1e1f22"));
    EXPECT_EQ(active(palette, QPalette::Base), QString("#2b2d30"));
    EXPECT_EQ(active(palette, QPalette::Text), QString("#dfe1e5"));
    EXPECT_EQ(active(palette, QPalette::WindowText), QString("#dfe1e5"));
    EXPECT_EQ(active(palette, QPalette::Highlight), QString("#2e436e"));
    EXPECT_EQ(color_name(palette, QPalette::Disabled, QPalette::Text), QString("#8c9096"));
}

TEST(Theme, HighContrastQPaletteIsBlackAndWhite) {
    const QPalette palette = to_qpalette(palette_by_id("high-contrast"));
    EXPECT_EQ(active(palette, QPalette::Window), QString("#000000"));
    EXPECT_EQ(active(palette, QPalette::Text), QString("#ffffff"));
}

TEST(Theme, DarkStylesheetHasBorderAndAccent) {
    const QString sheet = to_stylesheet(palette_by_id("dark"));
    EXPECT_TRUE(sheet.contains("#3c3f44"));
    EXPECT_TRUE(sheet.contains("#4c8dff"));
}

TEST(Theme, LightStylesheetHasBorderAndAccent) {
    const QString sheet = to_stylesheet(palette_by_id("light"));
    EXPECT_TRUE(sheet.contains("#d0d4da"));
    EXPECT_TRUE(sheet.contains("#1f5fcf"));
}

TEST(Theme, EveryBuiltInPaletteIsRendered) {
    for (const auto& palette : built_in_palettes()) {
        const QPalette qpalette = to_qpalette(palette);
        EXPECT_EQ(active(qpalette, QPalette::Base), hex_name(palette.base));
        const QString sheet = to_stylesheet(palette);
        EXPECT_TRUE(sheet.contains(hex_name(palette.border)));
        EXPECT_TRUE(sheet.contains(hex_name(palette.accent)));
    }
}

TEST(Theme, UsesTheFusionStyleThatHonoursThePalette) {
    EXPECT_EQ(application_style(), QString("Fusion"));
}

TEST(Theme, StylesheetDrawsPushButtonsWithThePaletteColors) {
    for (const auto& palette : built_in_palettes()) {
        const QString rule = rule_of(to_stylesheet(palette), "QPushButton");
        EXPECT_TRUE(has_property(rule, "color", palette.text));
        EXPECT_TRUE(has_property(rule, "background", palette.base));
        EXPECT_TRUE(rule.contains(hex_name(palette.border)));
    }
}

TEST(Theme, StylesheetDrawsDockTitleButtonsWithThePaletteColors) {
    for (const auto& palette : built_in_palettes()) {
        const QString sheet = to_stylesheet(palette);
        const QString title = rule_of(sheet, "QDockWidget::title");
        EXPECT_TRUE(has_property(title, "background", palette.window));
        EXPECT_TRUE(has_property(title, "color", palette.text));
    }
}

TEST(Theme, DockTitleButtonsShowTheirIconOnTheTitleColor) {
    for (const auto& palette : built_in_palettes()) {
        const QString sheet = to_stylesheet(palette);
        const QString buttons = rule_of(sheet, "QDockWidget::close-button, QDockWidget::float-button");
        EXPECT_TRUE(buttons.contains("background: transparent")) << palette.id;
        EXPECT_FALSE(buttons.contains(hex_name(palette.muted))) << palette.id;
        const QString hover = rule_of(sheet, "QDockWidget::close-button:hover, QDockWidget::float-button:hover");
        EXPECT_TRUE(hover.contains(hex_name(palette.accent))) << palette.id;
    }
}
