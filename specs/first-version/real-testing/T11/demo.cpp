#include <QApplication>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QLineEdit>
#include <QLabel>
#include <QElapsedTimer>
#include <QTimer>
#include <QFileDialog>
#include <cstdio>
#include <string>
import agentic_cmake.gui.open_project_dialog;
import agentic_cmake.gui.build_folder_filter;
using namespace agentic_cmake::gui;
static std::string S, E;
static void wait(int ms){QElapsedTimer t;t.start();while(t.elapsed()<ms)QApplication::processEvents();}
static void shot(QWidget& w,const char* f){bool ok=w.grab().save(QString::fromStdString(E+"/"+f),"BMP");std::printf("  saved %s ok=%d size=%dx%d\n",f,ok,w.width(),w.height());}
static void state(OpenProjectDialog& d,const char* tag){
  auto* ok=d.findChild<QDialogButtonBox*>("buttons")->button(QDialogButtonBox::Ok);
  auto* msg=d.findChild<QLabel*>("message");
  std::printf("[%s] build='%s' ok_enabled=%d msg_visible=%d msg='%s'\n",tag,
    d.findChild<QLineEdit*>("build_folder")->text().toStdString().c_str(),ok->isEnabled(),msg->isVisible(),msg->text().toStdString().c_str());
  bool clipped=false;
  for(auto* w: d.findChildren<QWidget*>()){ if(!w->isVisible()||w->parentWidget()!=&d) continue;
    QRect r=w->geometry(); QSize m=w->minimumSizeHint();
    if(!d.rect().contains(r)||r.width()<m.width()||r.height()<m.height()){clipped=true;std::printf("  CLIPPED %s geo=%dx%d+%d+%d min=%dx%d\n",w->objectName().toStdString().c_str(),r.width(),r.height(),r.x(),r.y(),m.width(),m.height());}
    if(auto* l=qobject_cast<QLabel*>(w); l&&l->wordWrap()&&r.height()<l->heightForWidth(r.width())){clipped=true;std::printf("  MSG CLIPPED h=%d need=%d\n",r.height(),l->heightForWidth(r.width()));}
  }
  std::printf("  clipped=%d\n",clipped);
}
int main(int argc,char** argv){
  QApplication app(argc,argv); S=argv[1]; E=argv[2];
  auto cm=[](OpenProjectDialog& d){return d.findChild<QLineEdit*>("cmake_lists_path");};
  OpenProjectDialog d; d.show(); wait(300);
  state(d,"empty"); shot(d,"1_empty.png");
  cm(d)->setText(QString::fromStdString(S+"/nope/CMakeLists.txt")); wait(100); state(d,"missing"); shot(d,"2_missing.png");
  cm(d)->setText(QString::fromStdString(S+"/projA/CMakeLists.txt")); wait(100); state(d,"projA"); shot(d,"3_prefilled.png");
  auto* bf=d.findChild<QLineEdit*>("build_folder");
  bf->setText(QString::fromStdString(S+"/projB/build")); wait(100); state(d,"other"); shot(d,"4_other_project.png");
  bf->setText(QString::fromStdString(S+"/projA")); wait(100); state(d,"nocache"); shot(d,"5_no_cache.png");
  bf->clear(); wait(100); state(d,"cleared"); shot(d,"6_cleared.png");
  cm(d)->setText(QString::fromStdString(S+"/projB/sub/../CMakeLists.txt")); cm(d)->setText(QString::fromStdString(S+"/projB/sub")); wait(50);
  std::printf("[sub folder as cmakelists] ok=%d\n", d.findChild<QDialogButtonBox*>("buttons")->button(QDialogButtonBox::Ok)->isEnabled());
  // B21 no build: projB/sub has no CMakeLists; create one in scratch
  cm(d)->setText(QString::fromStdString(S+"/nobuild/CMakeLists.txt")); wait(50); state(d,"nobuild"); shot(d,"7_no_default_build.png");
  // A1 full flow + accept
  cm(d)->setText(QString::fromStdString(S+"/projA/CMakeLists.txt")); bf->setText(QString::fromStdString(S+"/projB/build")); bf->clear(); wait(50);
  QTimer::singleShot(200,[&]{ d.findChild<QDialogButtonBox*>("buttons")->button(QDialogButtonBox::Ok)->click(); });
  int r=d.exec(); auto b=d.build_folder();
  std::printf("[A1 accept] result=%d cmake='%s' build=%s\n",r,d.cmake_lists_path().string().c_str(), b? b->string().c_str():"<none>");
  // B23 browse dialog
  BuildFolderDialog bd(S); bd.show(); wait(800); shot(bd,"8_browse.png");
  for(auto f:{"projA/build","projB/build","projA","projB/sub"}){
    auto p=S+"/"+f; auto c=build_folder_choice(p,S+"/projA");
    std::printf("[choice for projA] %s -> %d (0=Selectable 1=BrowseOnly 2=Rejected)\n",f,(int)c);}
  BuildFolderDialog ba(S+"/projA"); ba.show(); wait(600); shot(ba,"9_browse_projA.png");
  for(auto f:{"projA","projB/build","projA/build"}){ ba.selectFile(QString::fromStdString(S+"/"+f)); ba.setDirectory(QString::fromStdString(S+"/"+f)); wait(200);
    ba.accept(); wait(100); std::printf("[accept in dialog] %s -> accepted=%d visible=%d\n",f,ba.result()==QDialog::Accepted,ba.isVisible()); if(!ba.isVisible()) break; }
  return 0;
}
