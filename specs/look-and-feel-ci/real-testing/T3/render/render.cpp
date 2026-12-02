#include <QApplication>
#include <QGraphicsView>
#include <QImage>
#include <QPainter>
#include <QGraphicsSimpleTextItem>
import std;
import agentic_cmake.model.project_loader;
import agentic_cmake.gui.palette;
import agentic_cmake.gui.dependency_graph_scene;
using namespace agentic_cmake;
int main(int argc, char** argv) {
    QApplication app(argc, argv);
    auto loaded = model::load_project(argv[1], std::filesystem::path(argv[2]));
    if (!loaded) { std::println("load error: {}", loaded.error()); return 1; }
    for (std::string id : {"dark", "light", "high-contrast"}) {
        gui::DependencyGraphScene scene;
        const auto palette = gui::palette_by_id(id);
        scene.set_palette(palette);
        scene.show_project(loaded->project);
        QImage image(scene.sceneRect().size().toSize() * 2, QImage::Format_ARGB32);
        image.fill(QColor(palette.window.red, palette.window.green, palette.window.blue));
        QPainter painter(&image);
        painter.setRenderHint(QPainter::Antialiasing);
        scene.render(&painter);
        painter.end();
        image.save(QString::fromStdString(std::string(argv[3]) + "/graph_" + id + ".bmp"));
        for (const auto& t : loaded->project.targets()) {
            auto* n = scene.node(t.name);
            if (!n) continue;
            QColor f = n->brush().color(), l;
            for (auto* c : n->childItems()) if (auto* x = dynamic_cast<QGraphicsSimpleTextItem*>(c)) l = x->brush().color();
            auto lum=[](QColor c){auto ch=[](double v){v/=255;return v<=0.03928?v/12.92:std::pow((v+0.055)/1.055,2.4);};return 0.2126*ch(c.red())+0.7152*ch(c.green())+0.0722*ch(c.blue());};
            double a=lum(f),b=lum(l); double r=(std::max(a,b)+0.05)/(std::min(a,b)+0.05);
            std::println("{} {} type={} fill={} label={} contrast={:.2f}", id, t.name, int(t.type), f.name().toStdString(), l.name().toStdString(), r);
        }
    }
    QGraphicsView view; gui::DependencyGraphScene s; s.show_project(loaded->project); view.setScene(&s);
    view.resize(700, 500); view.show(); app.processEvents();
    view.grab().save(QString::fromStdString(std::string(argv[3]) + "/view_dark_default.bmp"));
}
