#include <QApplication>
#include <QGraphicsView>
#include <QGraphicsRectItem>
#include <QBrush>
#include <QPixmap>
#include <cstdio>
#include "gui/dependency_graph_scene.h"
#include "gui/palette.h"
#include "model/project.h"
using namespace agentic_cmake;
int main(int argc, char** argv) {
    QApplication app(argc, argv);
    using model::TargetType;
    model::Directory root{.source_path = ".", .targets = {"app", "core", "plugin", "shared", "headers"}};
    model::Directory ext{.source_path = "/usr/lib", .external = true};
    std::vector<model::Target> targets{
        {.name = "app", .type = TargetType::Executable, .dependencies = {"core", "shared", "Threads::Threads", "m"}},
        {.name = "core", .type = TargetType::StaticLibrary, .dependencies = {"headers", "Qt6::Core", "fmt::fmt"}},
        {.name = "shared", .type = TargetType::SharedLibrary, .dependencies = {"headers", "z"}},
        {.name = "plugin", .type = TargetType::ModuleLibrary, .dependencies = {"core"}},
        {.name = "headers", .type = TargetType::InterfaceLibrary},
        {.name = "Threads::Threads", .type = TargetType::InterfaceLibrary, .directory = 1, .external = true},
        {.name = "m", .type = TargetType::Utility, .directory = 1, .external = true},
        {.name = "z", .type = TargetType::Utility, .directory = 1, .external = true},
        {.name = "Qt6::Core", .type = TargetType::SharedLibrary, .directory = 1, .external = true},
        {.name = "fmt::fmt", .type = TargetType::StaticLibrary, .directory = 1, .external = true},
    };
    model::Project project({root, ext}, targets);
    for (const auto& palette : gui::built_in_palettes()) {
        gui::DependencyGraphScene scene;
        scene.set_palette(palette);
        scene.show_project(project);
        std::printf("== %s window=#%02x%02x%02x external=#%02x%02x%02x\n", palette.name, palette.window.red,
                    palette.window.green, palette.window.blue, palette.external.red, palette.external.green,
                    palette.external.blue);
        for (const auto& box : gui::node_boxes(palette, project)) {
            const gui::Color fill{static_cast<std::uint8_t>(box.color.red()), static_cast<std::uint8_t>(box.color.green()), static_cast<std::uint8_t>(box.color.blue())};
            const gui::Color text{static_cast<std::uint8_t>(box.text_color.red()), static_cast<std::uint8_t>(box.text_color.green()), static_cast<std::uint8_t>(box.text_color.blue())};
            std::printf("  %-18s fill=%s label=%s contrast=%.2f\n", box.name.c_str(), qPrintable(box.color.name()),
                        qPrintable(box.text_color.name()), gui::contrast_ratio(fill, text));
        }
        QGraphicsView view(&scene);
        view.setRenderHint(QPainter::Antialiasing);
        view.setBackgroundBrush(QColor(palette.window.red, palette.window.green, palette.window.blue));
        view.resize(1000, 420);
        view.show();
        app.processEvents();
        view.grab().save(QString("graph_%1.png").arg(QString::fromUtf8(palette.id.data(), palette.id.size())));
    }
    return 0;
}
