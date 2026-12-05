#include <gtest/gtest.h>

#include "gui/palette.h"
#include "gui/theme.h"

using agentic_cmake::gui::built_in_palettes;
using agentic_cmake::gui::palette_by_id;
using agentic_cmake::gui::to_qpalette;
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

TEST(Theme, EveryBuiltInPaletteIsRendered) {
    for (const auto& palette : built_in_palettes()) {
        const QPalette qpalette = to_qpalette(palette);
        EXPECT_EQ(active(qpalette, QPalette::Base), hex_name(palette.base));
    }
}

TEST(Theme, FusionDrawsFramesAndPlaceholdersWithThePaletteColors) {
    for (const auto& palette : built_in_palettes()) {
        const QPalette qpalette = to_qpalette(palette);
        EXPECT_EQ(active(qpalette, QPalette::Mid), hex_name(palette.border)) << palette.id;
        EXPECT_EQ(active(qpalette, QPalette::Dark), hex_name(palette.border)) << palette.id;
        EXPECT_EQ(active(qpalette, QPalette::PlaceholderText), hex_name(palette.muted)) << palette.id;
    }
}

TEST(Theme, UsesTheFusionStyleThatHonoursThePalette) {
    EXPECT_EQ(application_style(), QString("Fusion"));
}
