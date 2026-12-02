#include <QApplication>
#include <QTimer>
#include <QLineEdit>
#include <QDialog>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QTreeView>
#include <QGraphicsView>
#include <QGraphicsSimpleTextItem>
#include <QGraphicsTextItem>
#include <QStatusBar>
#include <QMessageBox>
#include <QScreen>
#include <QElapsedTimer>
#include <QMouseEvent>
namespace QTest{ inline void qWait(int ms){QElapsedTimer t;t.start();while(t.elapsed()<ms){QApplication::processEvents(QEventLoop::AllEvents,20);} }
inline void mouseClick(QWidget* w,Qt::MouseButton,Qt::KeyboardModifiers,QPoint p){
 QPointF g=w->mapToGlobal(p);
 QMouseEvent pr(QEvent::MouseButtonPress,p,g,Qt::LeftButton,Qt::LeftButton,{}); QApplication::sendEvent(w,&pr);
 QMouseEvent re(QEvent::MouseButtonRelease,p,g,Qt::LeftButton,Qt::NoButton,{}); QApplication::sendEvent(w,&re);} }
#include <cstdio>
#include <cstdlib>
#include <functional>
import agentic_cmake.gui.main_window;
static QString out;
static void shot(QWidget* w, const char* n){ QApplication::processEvents(); bool ok=w->grab().save(out+"/"+n+"_win.png","PNG"); std::printf("shot %s ok=%d\n",n,ok); std::system(qPrintable("screencapture -x '"+out+"/"+n+".png'")); }
static void wait_until(std::function<bool()> f,int ms=60000){ for(int i=0;i<ms/50 && !f();++i) QTest::qWait(50);}
static void open(agentic_cmake::gui::MainWindow& w, QString path, const char* name){
  QTimer::singleShot(500,[path]{ auto* d=qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if(!d){std::puts("no dialog");return;}
    d->findChild<QLineEdit*>("cmake_lists_path")->setText(path);
    QTest::qWait(200);
    d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();});
  w.findChild<QAction*>("action_open")->trigger();
  QTest::qWait(100);
  std::printf("%s status after open: '%s'\n",name,qPrintable(w.statusBar()->currentMessage()));
  shot(&w,(QString(name)+"_loading").toUtf8());
  wait_until([&]{return w.statusBar()->currentMessage().isEmpty() || QApplication::activeModalWidget();});
  QTest::qWait(800);
  std::printf("%s title='%s' status='%s'\n",name,qPrintable(w.windowTitle()),qPrintable(w.statusBar()->currentMessage()));
}
static void click_tree(QTreeView* t, QString text){
  auto* m=t->model(); std::function<QModelIndex(QModelIndex)> f=[&](QModelIndex p)->QModelIndex{
    for(int r=0;r<m->rowCount(p);++r){auto i=m->index(r,0,p); if(i.data().toString()==text) return i; auto c=f(i); if(c.isValid()) return c;} return {};};
  auto i=f({}); if(!i.isValid()){std::printf("tree item %s not found\n",qPrintable(text));return;}
  t->scrollTo(i); QTest::mouseClick(t->viewport(),Qt::LeftButton,{},t->visualRect(i).center()); QTest::qWait(500);
  std::printf("clicked tree '%s' current='%s'\n",qPrintable(text),qPrintable(t->currentIndex().data().toString()));
}
int main(int c,char**v){ QApplication a(c,v); out=v[1];
  agentic_cmake::gui::MainWindow w; w.resize(1280,800); w.show(); QTest::qWait(1000);
  open(w,QString(v[2])+"/CMakeLists.txt","good"); shot(&w,"02_good_loaded");
  auto* t=w.findChild<QTreeView*>(); auto* g=w.findChild<QGraphicsView*>();
  if(t) t->expandAll(); QTest::qWait(300); shot(&w,"03_tree_expanded");
  click_tree(t,"utils"); shot(&w,"04_tree_target_utils");
  for(auto* it: g->scene()->items()){ QString s; if(auto* x=dynamic_cast<QGraphicsSimpleTextItem*>(it)) s=x->text(); if(auto* x=dynamic_cast<QGraphicsTextItem*>(it)) s=x->toPlainText();
    std::printf("graph item type=%d text='%s' selected=%d\n",it->type(),qPrintable(s),it->isSelected()); }
  for(auto* it: g->scene()->items()){ QString s; if(auto* x=dynamic_cast<QGraphicsSimpleTextItem*>(it)) s=x->text(); if(auto* x=dynamic_cast<QGraphicsTextItem*>(it)) s=x->toPlainText();
    if(s.contains("demo_app")){ QPoint p=g->mapFromScene(it->sceneBoundingRect().center()); QTest::mouseClick(g->viewport(),Qt::LeftButton,{},p); QTest::qWait(500); break; } }
  std::printf("after graph click tree current='%s'\n",qPrintable(t->currentIndex().data().toString()));
  shot(&w,"05_graph_click_demo_app");
  click_tree(t,"core"); click_tree(t,"lib/core"); shot(&w,"06_tree_dir_lib");
  click_tree(t,"core"); click_tree(t,"app"); shot(&w,"07_tree_dir_app");
  open(w,QString(v[3])+"/CMakeLists.txt","bad");
  auto* box=qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
  if(!box) for(auto* tw: QApplication::topLevelWidgets()) if(auto* b=qobject_cast<QMessageBox*>(tw); b&&b->isVisible()) box=b;
  if(box){ std::printf("error box title='%s'\ntext=%s\n",qPrintable(box->windowTitle()),qPrintable(box->text())); QTest::qWait(500); std::system(qPrintable("screencapture -x '"+out+"/08_bad_error.png'")); box->accept(); }
  else std::puts("NO ERROR BOX");
  QTest::qWait(500); std::printf("after bad title='%s'\n",qPrintable(w.windowTitle())); shot(&w,"09_after_bad");
  return 0; }
