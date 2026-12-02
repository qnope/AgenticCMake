#include <QApplication>
#include <QTreeView>
#include <QItemSelectionModel>
#include <QAbstractItemModel>
#include <iostream>
#include <QPixmap>
#include <QImage>
#include <string>
import agentic_cmake.model.project;
import agentic_cmake.gui.project_tree_panel;
using namespace agentic_cmake::model;
static void dump(QAbstractItemModel* m, QModelIndex p, int d) {
  for (int r = 0; r < m->rowCount(p); ++r) { auto i = m->index(r, 0, p);
    std::cout << std::string(d*2,' ') << i.data().toString().toStdString() << "\n"; dump(m, i, d+1); }
}
int main(int argc, char** argv) {
  QApplication app(argc, argv);
  bool nested = argc > 2 && std::string(argv[2]) == "nested";
  Project p = nested
   ? Project{{Directory{.source_path=".",.subdirectories={1,2},.targets={"zz_app","editor"}},
       Directory{.source_path="math",.parent=0,.targets={"math"}},
       Directory{.source_path="core",.parent=0,.subdirectories={3},.targets={"core"}},
       Directory{.source_path="core/render",.parent=2,.targets={"render_gl","render"}}},
      {Target{.name="zz_app",.directory=0},Target{.name="editor",.directory=0},Target{.name="math",.directory=1},
       Target{.name="core",.directory=2},Target{.name="render_gl",.directory=3},Target{.name="render",.directory=3}}}
   : Project{{Directory{.source_path=".",.subdirectories={1,2},.targets={"zz_app","editor"}},
       Directory{.source_path="math",.parent=0,.targets={"math"}},
       Directory{.source_path="core/render",.parent=0,.targets={"render_gl","render"}}},
      {Target{.name="zz_app",.directory=0},Target{.name="editor",.directory=0},Target{.name="math",.directory=1},
       Target{.name="render_gl",.directory=2},Target{.name="render",.directory=2}}};
  agentic_cmake::gui::ProjectTreePanel panel;
  panel.show_project(p, std::string(getenv("HOME")) + "/dev/MyEngine");
  panel.on_target_selected([](const std::string& s){ std::cout << "target-selected " << s << "\n"; });
  panel.on_directory_selected([](const std::string& s){ std::cout << "directory-selected " << s << "\n"; });
  auto* tree = panel.findChild<QTreeView*>(); auto* m = tree->model();
  dump(m, {}, 0);
  auto root = m->index(0,0);
  for (int r = 0; r < m->rowCount(root); ++r) tree->selectionModel()->setCurrentIndex(m->index(r,0,root), QItemSelectionModel::ClearAndSelect);
  std::cout << "select_target(render):\n"; panel.select_target("render");
  std::cout << "current=" << tree->currentIndex().data().toString().toStdString() << "\n";
  panel.resize(320, 300); panel.show(); app.processEvents();
  auto px = panel.grab(); std::cout << "null=" << px.isNull() << " saved=" << px.toImage().save(QString(argv[1])) << "\n";
}
