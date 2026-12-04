#include <gtest/gtest.h>

#include "model/project.h"

#include "gui/palette.h"

using agentic_cmake::gui::built_in_palettes;
using agentic_cmake::gui::Color;
using agentic_cmake::gui::contrast_ratio;
using agentic_cmake::gui::display_name;
using agentic_cmake::gui::hex;
using agentic_cmake::gui::Palette;
using agentic_cmake::gui::palette_by_id;
using agentic_cmake::gui::relative_luminance;
using agentic_cmake::gui::type_color;
using agentic_cmake::model::TargetType;

namespace {

std::vector<Color> type_colors(const Palette& palette) {
    return {palette.executable, palette.static_library, palette.shared_library,
            palette.interface_library, palette.module_library, palette.unknown};
}

}  // namespace

TEST(Palette, BuiltInPalettesAreDarkLightAndHighContrastInThisOrder) {
    const auto palettes = built_in_palettes();
    ASSERT_EQ(palettes.size(), 3U);
    EXPECT_EQ(palettes[0].id, "dark");
    EXPECT_EQ(palettes[1].id, "light");
    EXPECT_EQ(palettes[2].id, "high-contrast");
    for (const auto& palette : palettes) {
        EXPECT_FALSE(display_name(palette).isEmpty());
    }
}

TEST(Palette, DarkHasThePrototypeUiColors) {
    const auto dark = palette_by_id("dark");
    EXPECT_EQ(dark.window, hex(0x1e1f22));
    EXPECT_EQ(dark.base, hex(0x2b2d30));
    EXPECT_EQ(dark.text, hex(0xdfe1e5));
    EXPECT_EQ(dark.muted, hex(0x8c9096));
    EXPECT_EQ(dark.border, hex(0x3c3f44));
    EXPECT_EQ(dark.accent, hex(0x4c8dff));
    EXPECT_EQ(dark.selection, hex(0x2e436e));
}

TEST(Palette, DarkHasThePrototypeTargetTypeColors) {
    const auto dark = palette_by_id("dark");
    EXPECT_EQ(type_color(dark, TargetType::Executable), hex(0x4c8dff));
    EXPECT_EQ(type_color(dark, TargetType::StaticLibrary), hex(0x3fb68b));
    EXPECT_EQ(type_color(dark, TargetType::SharedLibrary), hex(0xe0a030));
    EXPECT_EQ(type_color(dark, TargetType::InterfaceLibrary), hex(0xa77bf3));
    EXPECT_EQ(type_color(dark, TargetType::ModuleLibrary), hex(0xe06c9f));
    EXPECT_EQ(type_color(dark, TargetType::Utility), hex(0x7d838c));
    EXPECT_EQ(type_color(dark, TargetType::ObjectLibrary), hex(0x7d838c));
}

TEST(Palette, LightHasALightWindowAndReadableDarkText) {
    const auto light = palette_by_id("light");
    EXPECT_GT(relative_luminance(light.window), relative_luminance(light.text));
    EXPECT_GE(contrast_ratio(light.text, light.window), 4.5);
}

TEST(Palette, HighContrastHasWhiteOnBlackAndDistinctTypeColors) {
    const auto high = palette_by_id("high-contrast");
    EXPECT_EQ(high.window, hex(0x000000));
    EXPECT_EQ(high.text, hex(0xffffff));
    EXPECT_GE(contrast_ratio(high.text, high.window), 7.0);
    auto colors = type_colors(high);
    std::ranges::sort(colors);
    EXPECT_EQ(std::ranges::adjacent_find(colors), colors.end());
}

TEST(Palette, EveryPaletteHasDistinctTypeColorsReadableOnItsWindow) {
    for (const auto& palette : built_in_palettes()) {
        auto colors = type_colors(palette);
        for (const auto& color : colors) {
            EXPECT_GE(contrast_ratio(color, palette.window), 3.0) << palette.id;
        }
        std::ranges::sort(colors);
        EXPECT_EQ(std::ranges::adjacent_find(colors), colors.end()) << palette.id;
    }
}

TEST(Palette, ContrastRatioOfBlackAndWhiteIsTwentyOne) {
    EXPECT_DOUBLE_EQ(contrast_ratio(hex(0xffffff), hex(0x000000)), 21.0);
    EXPECT_DOUBLE_EQ(contrast_ratio(hex(0x000000), hex(0xffffff)), 21.0);
}

TEST(Palette, LookupByIdFallsBackToDark) {
    EXPECT_EQ(palette_by_id("light").id, "light");
    EXPECT_EQ(palette_by_id("high-contrast").id, "high-contrast");
    EXPECT_EQ(palette_by_id("nope").id, "dark");
    EXPECT_EQ(palette_by_id("").id, "dark");
}

TEST(Palette, EveryPaletteHasAnExternalColorDistinctFromItsWindowAndTypeColors) {
    for (const auto& palette : built_in_palettes()) {
        EXPECT_NE(palette.external, palette.window) << palette.id;
        for (const auto& color : type_colors(palette)) {
            EXPECT_NE(palette.external, color) << palette.id;
        }
    }
}
