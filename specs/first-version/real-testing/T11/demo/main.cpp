#include <QApplication>
#include <QLineEdit>
#include <QLabel>
#include <QPushButton>
#include <QDialogButtonBox>
#include <QTimer>
#include <cstdio>
import agentic_cmake.gui.open_project_dialog;
import agentic_cmake.gui.build_folder_filter;
using namespace agentic_cmake::gui;
int main(int argc, char** argv) {
  QApplication app(argc, argv);
  std::string F = argv[1];
  OpenProjectDialog d; d.show(); app.processEvents();
  auto edits = d.findChildren<QLineEdit*>();
  QLineEdit* cm = d.findChild<QLineEdit*>("cmake_lists_path");
  QLineEdit* bf = d.findChild<QLineEdit*>("build_folder");
  QLabel* msg = d.findChild<QLabel*>("message");
  auto ok = d.findChild<QDialogButtonBox*>("buttons")->button(QDialogButtonBox::Ok);
  auto shot = [&](const char* n, const char* step){ app.processEvents();
    { auto p = d.grab(); bool s = p.save(QString::fromStdString(F + "/" + n + ".bmp")); std::printf("grab %dx%d saved=%d\n", p.width(), p.height(), s); }
    std::printf("%s: cmake='%s' build='%s' ok=%d msg_visible=%d msg='%s'\n", step, cm->text().toUtf8().data(), bf->text().toUtf8().data(), ok->isEnabled(), msg->isVisible(), msg->text().toUtf8().data()); };
  shot("0_empty", "empty");
  cm->setText(QString::fromStdString(F + "/fixtures/a/nope.txt")); shot("1_missing", "B20 missing");
  cm->setText(QString::fromStdString(F + "/fixtures/a/CMakeLists.txt")); shot("2_prefilled", "A1/B21 prefill");
  bf->setText(QString::fromStdString(F + "/fixtures/b/build")); shot("3_other", "B22 other project");
  bf->setText(QString::fromStdString(F + "/fixtures/a/plain")); shot("4_nocache", "B22 no cache");
  bf->clear(); shot("5_cleared", "cleared");
  QTimer::singleShot(0, [&]{ ok->click(); });
  int r = d.exec();
  std::printf("exec=%d path='%s' build=%s\n", r, d.cmake_lists_path().c_str(), d.build_folder() ? d.build_folder()->c_str() : "<none>");
  std::printf("filter a/build=%d b/build=%d a/plain=%d (0 Sel,1 Browse,2 Rej)\n",
    (int)build_folder_choice(F+"/fixtures/a/build", F+"/fixtures/a"),
    (int)build_folder_choice(F+"/fixtures/b/build", F+"/fixtures/a"),
    (int)build_folder_choice(F+"/fixtures/a/plain", F+"/fixtures/a"));
  // B21 negative: b has no build in b? use a fresh source without build
  cm->setText(QString::fromStdString(F + "/fixtures/a/plain/../CMakeLists.txt"));
  BuildFolderDialog bd(F + "/fixtures", nullptr); bd.show(); bd.resize(700,450);
  QTimer::singleShot(800, [&]{ bd.grab().save(QString::fromStdString(F + "/6_browse.bmp")); bd.reject(); });
  bd.exec();
}
