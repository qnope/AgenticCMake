#include <QApplication>
#include <iostream>
#include "gui/dependency_graph_panel.h"
int main(int argc, char** argv) {
    QApplication a(argc, argv);
    { agentic_cmake::gui::DependencyGraphPanel panel; panel.show(); QApplication::processEvents();
      std::cout << "destroying panel" << std::endl; }
    std::cout << "panel destroyed" << std::endl;
}
