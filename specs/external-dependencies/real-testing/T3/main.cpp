#include <iostream>
#include <string>
#include <QApplication>
#include <QTreeView>
#include <QTest>
#include "gui/project_tree_panel.h"
#include "model/project.h"
#include "model/project_tree_model.h"

using namespace agentic_cmake;
using model::Directory; using model::Target; using model::TargetType;

static void print(const QAbstractItemModel& m, const QModelIndex& parent, int depth) {
    for (int r = 0; r < m.rowCount(parent); ++r) {
        auto i = m.index(r, 0, parent);
        std::cout << std::string(depth * 2, ' ') << i.data().toString().toStdString() << "\n";
        print(m, i, depth + 1);
    }
}

static model::Project with_externals() {
    std::vector<Directory> dirs{
        {.source_path = "/src/demo", .parent = std::nullopt, .subdirectories = {1, 2},
         .targets = {"app", "Threads::Threads", "zlib", "m"}},
        {.source_path = "/src/demo/lib", .parent = 0, .targets = {"core"}},
        {.source_path = "/src/demo/build/_deps/fmt-src", .parent = 0, .targets = {"fmt"}, .external = true},
    };
    std::vector<Target> targets{
        {.name = "app", .type = TargetType::Executable, .directory = 0,
         .dependencies = {"core", "Threads::Threads", "zlib", "fmt", "m"}},
        {.name = "core", .type = TargetType::StaticLibrary, .directory = 1},
        {.name = "Threads::Threads", .type = TargetType::InterfaceLibrary, .directory = 0, .external = true},
        {.name = "zlib", .type = TargetType::StaticLibrary, .directory = 0, .external = true},
        {.name = "m", .type = TargetType::Utility, .directory = 0, .external = true},
        {.name = "fmt", .type = TargetType::StaticLibrary, .directory = 2, .external = true},
    };
    return {dirs, targets};
}

static model::Project without_externals() {
    std::vector<Directory> dirs{
        {.source_path = "/src/plain", .parent = std::nullopt, .subdirectories = {1}, .targets = {"app"}},
        {.source_path = "/src/plain/lib", .parent = 0, .targets = {"core"}},
    };
    std::vector<Target> targets{
        {.name = "app", .type = TargetType::Executable, .directory = 0, .dependencies = {"core"}},
        {.name = "core", .type = TargetType::StaticLibrary, .directory = 1},
    };
    return {dirs, targets};
}

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    int rc = 0;
    for (auto [name, project, folder] : {std::tuple{"with", with_externals(), "/src/demo"},
                                         std::tuple{"without", without_externals(), "/src/plain"}}) {
        gui::ProjectTreePanel panel;
        panel.resize(320, 360);
        std::string selected_target, selected_dir;
        panel.on_target_selected([&](const std::string& t) { selected_target = t; });
        panel.on_directory_selected([&](const std::string& d) { selected_dir = d; });
        panel.show_project(project, folder);
        panel.show();
        auto* tree = panel.findChild<QTreeView*>("tree");
        tree->expandAll();
        QApplication::processEvents();
        std::cout << "=== project " << name << " externals ===\n";
        print(*tree->model(), {}, 0);
        panel.grab().save(QString::fromStdString(std::string{"tree_"} + name + ".png"));
        if (std::string{name} == "with") {
            model::ProjectTreeModel m(project, folder);
            for (auto t : {"Threads::Threads", "zlib", "m", "fmt", "core", "app"}) {
                auto i = m.find_target(t);
                std::cout << "find_target(" << t << "): valid=" << i.isValid()
                          << " label=" << i.data().toString().toStdString()
                          << " parent=" << i.parent().data().toString().toStdString() << "\n";
            }
            // real mouse clicks on the external targets in the view
            for (auto t : {"zlib", "fmt", "Threads::Threads", "core"}) {
                selected_target.clear();
                auto src = m.find_target(t);
                // find same row in view model
                auto vm = tree->model();
                QModelIndex hit;
                std::function<void(const QModelIndex&)> walk = [&](const QModelIndex& p) {
                    for (int r = 0; r < vm->rowCount(p); ++r) { auto i = vm->index(r, 0, p);
                        if (i.data().toString().toStdString() == t && vm->rowCount(i) == 0) hit = i; walk(i); } };
                walk({});
                QTest::mouseClick(tree->viewport(), Qt::LeftButton, {}, tree->visualRect(hit).center());
                QApplication::processEvents();
                std::cout << "click " << t << " -> listener got '" << selected_target << "', current="
                          << tree->currentIndex().data().toString().toStdString() << "\n";
                if (selected_target != t) rc = 1;
                (void)src;
            }
            panel.select_target("zlib");
            QApplication::processEvents();
            std::cout << "select_target(zlib) -> current=" << tree->currentIndex().data().toString().toStdString()
                      << " parent=" << tree->currentIndex().parent().data().toString().toStdString() << "\n";
            panel.grab().save("tree_with_selected_zlib.png");
        }
    }
    return rc;
}
