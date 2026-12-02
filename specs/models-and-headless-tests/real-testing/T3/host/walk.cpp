
#include <QCoreApplication>
#include <QModelIndex>
#include <iostream>
import agentic_cmake.model.project_loader;
import agentic_cmake.model.project_tree_model;
using namespace agentic_cmake::model;
void walk(const ProjectTreeModel& m, const QModelIndex& p, int depth) {
  for (int r = 0; r < m.rowCount(p); ++r) {
    auto i = m.index(r, 0, p);
    std::cout << std::string(depth * 2, ' ') << m.data(i).toString().toStdString()
              << " [" << (m.kind(i) == NodeKind::Directory ? "Directory" : "Target") << ", value=" << m.value(i) << "]\n";
    walk(m, i, depth + 1);
  }
}
int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  auto loaded = load_project(argv[1], std::nullopt);
  if (!loaded) { std::cerr << "load error: " << loaded.error() << "\n"; return 1; }
  ProjectTreeModel m(loaded->project, argv[1]);
  walk(m, {}, 0);
  for (auto n : {"alpha", "core", "zz"}) {
    auto i = m.find_target(n);
    std::cout << "find_target(" << n << "): " << (i.isValid() ? "valid -> " + m.data(i).toString().toStdString() + " parent=" + m.data(i.parent()).toString().toStdString() : std::string("invalid")) << "\n";
  }
  std::cout << "QApplication instance: " << "no (QCoreApplication only, no Qt Widgets linked)" << "\n";
}
