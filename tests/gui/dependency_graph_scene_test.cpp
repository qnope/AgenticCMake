#include <gtest/gtest.h>

#include "model/project.h"

#include "gui/dependency_graph_scene.h"
#include "gui/graph_view.h"
#include "gui/palette.h"

using namespace agentic_cmake::model;
using namespace agentic_cmake::gui;

namespace {

Target target(std::string name, TargetType type, std::vector<std::string> dependencies = {}) {
    return Target{.name = std::move(name), .type = type, .dependencies = std::move(dependencies)};
}

Project project(std::vector<Target> targets) { return Project{{Directory{.source_path = "."}}, std::move(targets)}; }

const NodeBox& box(const std::vector<NodeBox>& boxes, const std::string& name) {
    const auto found = std::ranges::find(boxes, name, &NodeBox::name);
    EXPECT_NE(found, boxes.end()) << name;
    return *found;
}

bool touches(const QRectF& rect, QPointF point) { return rect.adjusted(-1, -1, 1, 1).contains(point); }

}  // namespace

TEST(DependencyGraphSceneTest, HasOneNamedNodePerTarget) {
    const auto boxes = node_boxes(palette_by_id("dark"), project({target("app", TargetType::Executable),
                                           target("core", TargetType::StaticLibrary),
                                           target("util", TargetType::InterfaceLibrary)}));
    ASSERT_EQ(boxes.size(), 3u);
    std::vector<std::string> names;
    for (const auto& node : boxes) names.push_back(node.name);
    std::ranges::sort(names);
    EXPECT_EQ(names, (std::vector<std::string>{"app", "core", "util"}));
}

TEST(DependencyGraphSceneTest, ColorsNodesByTargetType) {
    const auto boxes = node_boxes(palette_by_id("dark"), project({target("app", TargetType::Executable),
                                           target("tool", TargetType::Executable),
                                           target("core", TargetType::SharedLibrary)}));
    EXPECT_EQ(box(boxes, "app").color, box(boxes, "tool").color);
    EXPECT_NE(box(boxes, "app").color, box(boxes, "core").color);
}

TEST(DependencyGraphSceneTest, PlacesHigherRowsAbove) {
    const auto boxes = node_boxes(palette_by_id("dark"), project({target("app", TargetType::Executable, {"core"}),
                                           target("core", TargetType::StaticLibrary)}));
    EXPECT_LT(box(boxes, "app").rect.center().y(), box(boxes, "core").rect.center().y());
}

TEST(DependencyGraphSceneTest, DrawsOneArrowPerDependencyFromTheTargetToItsDependency) {
    const auto graph = project({target("app", TargetType::Executable, {"core", "util"}),
                                target("core", TargetType::StaticLibrary), target("util", TargetType::StaticLibrary)});
    const auto boxes = node_boxes(palette_by_id("dark"), graph);
    const auto lines = dependency_lines(graph, boxes);
    ASSERT_EQ(lines.size(), 2u);
    for (const auto& line : lines) {
        EXPECT_TRUE(touches(box(boxes, "app").rect, line.p1()));
        EXPECT_TRUE(touches(box(boxes, "core").rect, line.p2()) || touches(box(boxes, "util").rect, line.p2()));
    }
}

TEST(DependencyGraphSceneTest, SelectedNodeIsVisiblyMarked) {
    const auto selected = node_pen(palette_by_id("dark"), true, false);
    const auto other = node_pen(palette_by_id("dark"), false, false);
    EXPECT_GE(selected.widthF(), 3.0);
    EXPECT_NE(selected.color(), other.color());
}

QColor qcolor(Color color) { return QColor(color.red, color.green, color.blue); }

Project all_types() {
    return project({target("exe", TargetType::Executable), target("static", TargetType::StaticLibrary),
                    target("shared", TargetType::SharedLibrary), target("interface", TargetType::InterfaceLibrary),
                    target("module", TargetType::ModuleLibrary), target("imported", TargetType::Utility)});
}

void expect_type_colors(const Palette& palette) {
    const auto graph = all_types();
    const auto boxes = node_boxes(palette, graph);
    ASSERT_EQ(boxes.size(), 6u);
    for (const auto& node : boxes) {
        EXPECT_EQ(node.color, qcolor(type_color(palette, graph.find_target(node.name)->type))) << node.name;
    }
}

TEST(DependencyGraphSceneTest, FillsNodesWithDarkTypeColors) { expect_type_colors(palette_by_id("dark")); }

TEST(DependencyGraphSceneTest, FillsNodesWithLightTypeColors) {
    expect_type_colors(palette_by_id("light"));
    EXPECT_NE(node_boxes(palette_by_id("light"), all_types())[0].color,
              node_boxes(palette_by_id("dark"), all_types())[0].color);
}

Color color_of(const QColor& color) {
    return Color{.red = static_cast<std::uint8_t>(color.red()),
                 .green = static_cast<std::uint8_t>(color.green()),
                 .blue = static_cast<std::uint8_t>(color.blue())};
}

TEST(DependencyGraphSceneTest, NodeTextIsPaletteTextOrWindowColorWhenReadable) {
    for (const auto& palette : built_in_palettes()) {
        for (const auto& node : node_boxes(palette, all_types())) {
            const auto fill = color_of(node.color);
            if (std::max(contrast_ratio(palette.text, fill), contrast_ratio(palette.window, fill)) >= 4.5) {
                EXPECT_TRUE(node.text_color == qcolor(palette.text) || node.text_color == qcolor(palette.window))
                    << palette.id << " " << node.name;
            }
        }
    }
}

TEST(DependencyGraphSceneTest, NodeTextIsReadableOnItsFill) {
    for (const auto& palette : built_in_palettes()) {
        for (const auto& node : node_boxes(palette, all_types())) {
            EXPECT_GE(contrast_ratio(color_of(node.text_color), color_of(node.color)), 4.5)
                << palette.id << " " << node.name;
        }
    }
}

Target external(std::string name, TargetType type) {
    auto result = target(std::move(name), type);
    result.external = true;
    return result;
}

TEST(DependencyGraphSceneTest, FillsExternalNodesWithTheExternalColorWhateverTheirType) {
    const auto palette = palette_by_id("dark");
    const auto boxes = node_boxes(palette, project({external("Qt6::Core", TargetType::InterfaceLibrary),
                                                    target("core", TargetType::StaticLibrary)}));
    EXPECT_EQ(box(boxes, "Qt6::Core").color, qcolor(palette.external));
    EXPECT_EQ(box(boxes, "core").color, qcolor(palette.static_library));
}

TEST(DependencyGraphSceneTest, ExternalNodeTextIsReadableOnTheExternalColor) {
    for (const auto& palette : built_in_palettes()) {
        const auto boxes = node_boxes(palette, project({external("m", TargetType::Utility)}));
        ASSERT_EQ(boxes.size(), 1u);
        EXPECT_EQ(boxes[0].color, qcolor(palette.external)) << palette.id;
        EXPECT_GE(contrast_ratio(color_of(boxes[0].text_color), palette.external), 4.5) << palette.id;
    }
}

Target conditional(std::string name, TargetType type) {
    auto result = target(std::move(name), type);
    result.conditional = true;
    return result;
}

QPen pen_of(const std::vector<NodeBox>& boxes, const std::string& name, bool selected) {
    return node_pen(palette_by_id("dark"), selected, box(boxes, name).conditional);
}

Color to_color(const QColor& color) {
    return Color{.red = static_cast<std::uint8_t>(color.red()),
                 .green = static_cast<std::uint8_t>(color.green()),
                 .blue = static_cast<std::uint8_t>(color.blue())};
}

TEST(DependencyGraphSceneTest, NodeOutlineStandsOutOnTheBackgroundOfEveryBuiltInPalette) {
    constexpr double NonTextContrast = 3.0;
    for (const auto& palette : built_in_palettes()) {
        for (const bool conditional : {false, true}) {
            const auto outline = to_color(node_pen(palette, false, conditional).color());
            EXPECT_GE(contrast_ratio(outline, palette.window), NonTextContrast) << palette.id;
            EXPECT_GE(contrast_ratio(outline, palette.base), NonTextContrast) << palette.id;
        }
    }
}

TEST(DependencyGraphSceneTest, ConditionalNodeHasADashedOutline) {
    const auto boxes = node_boxes(palette_by_id("dark"), project({conditional("app", TargetType::Executable),
                                                                  target("core", TargetType::StaticLibrary)}));
    EXPECT_EQ(pen_of(boxes, "app", false).style(), Qt::DashLine);
    EXPECT_EQ(pen_of(boxes, "app", true).style(), Qt::DashLine);
}

TEST(DependencyGraphSceneTest, NodeThatIsNotConditionalHasASolidOutline) {
    const auto boxes = node_boxes(palette_by_id("dark"), project({conditional("app", TargetType::Executable),
                                                                  target("core", TargetType::StaticLibrary)}));
    EXPECT_EQ(pen_of(boxes, "core", false).style(), Qt::SolidLine);
    EXPECT_EQ(pen_of(boxes, "core", true).style(), Qt::SolidLine);
}

TEST(GraphView, WheelUpZoomsInAndDownZoomsOut) {
    EXPECT_GT(zoom_factor(120), 1.0);
    EXPECT_LT(zoom_factor(-120), 1.0);
    EXPECT_DOUBLE_EQ(zoom_factor(0), 1.0);
}

TEST(DependencyGraphSceneTest, ChangedTargetsAreMarked) {
    const auto boxes = node_boxes(palette_by_id("dark"),
                                  project({target("app", TargetType::Executable), target("lib", TargetType::StaticLibrary)}),
                                  {"lib"});
    EXPECT_TRUE(box(boxes, "lib").changed);
    EXPECT_FALSE(box(boxes, "app").changed);
}
