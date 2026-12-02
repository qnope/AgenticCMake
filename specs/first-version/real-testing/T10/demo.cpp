#include <QApplication>
#include <QGraphicsItem>
#include <QGraphicsView>
#include <QScrollBar>
#include <QMouseEvent>
#include <QElapsedTimer>
#include <QThread>
#include <cstdio>
#include <string>
import agentic_cmake.model.project;
import agentic_cmake.gui.dependency_graph_panel;
using namespace agentic_cmake::model;
using agentic_cmake::gui::DependencyGraphPanel;
static void wait(int ms){QElapsedTimer t;t.start();while(t.elapsed()<ms)QApplication::processEvents();}
static void mouse(QWidget* w,QEvent::Type ty,QPoint p,Qt::MouseButtons b){QMouseEvent e(ty,QPointF(p),w->mapToGlobal(QPointF(p)),Qt::LeftButton,b,{});QApplication::sendEvent(w,&e);}
static void shot(QWidget& w, const char* f){ bool ok=w.grab().save(QString("/Users/amorrier/Programmation/AgenticCMake/specs/first-version/real-testing/T10/")+f,"BMP"); std::printf("saved %s ok=%d\n", f, ok); }
int main(int argc, char** argv){
  QApplication app(argc, argv);
  DependencyGraphPanel panel; panel.resize(500,450); panel.show(); wait(500);
  Project p{{Directory{.source_path="."}}, {
    Target{.name="app",.type=TargetType::Executable,.dependencies={"core"}},
    Target{.name="core",.type=TargetType::StaticLibrary,.dependencies={"util"}},
    Target{.name="util",.type=TargetType::InterfaceLibrary}}};
  std::string clicked; int clicks=0;
  panel.on_target_clicked([&](const std::string& n){clicked=n;++clicks;});
  panel.show_project(p); wait(200);
  for (auto n : {"app","core","util"}) { auto* it=panel.scene().node(n);
    std::printf("%s y=%.1f\n", n, it->sceneBoundingRect().center().y()); }
  std::printf("items=%lld clicks-after-show=%d\n",(long long)panel.scene().items().size(),clicks);
  shot(panel,"1_initial.bmp");
  auto* v=panel.view(); auto* vp=v->viewport();
  double s0=v->transform().m11();
  QPoint c=vp->rect().center();
  QWheelEvent up(c, vp->mapToGlobal(c), {}, {0,120}, Qt::NoButton, {}, Qt::NoScrollPhase, false);
  QApplication::sendEvent(vp,&up); QApplication::sendEvent(vp,&up); QApplication::sendEvent(vp,&up);
  double s1=v->transform().m11();
  std::printf("scale %.3f -> zoom in %.3f\n", s0, s1); wait(100); shot(panel,"2_zoomed_in.bmp");
  QWheelEvent dn(c, vp->mapToGlobal(c), {}, {0,-120}, Qt::NoButton, {}, Qt::NoScrollPhase, false);
  QApplication::sendEvent(vp,&dn); std::printf("zoom out %.3f\n", v->transform().m11());
  // drag background
  for(int i=0;i<6;++i) QApplication::sendEvent(vp,&up); wait(100);
  auto* core=panel.scene().node("core"); QPointF corePos=core->pos();
  QPoint bg(vp->width()-5,vp->height()-5); while(v->itemAt(bg)) bg-=QPoint(3,0);
  int h0=v->horizontalScrollBar()->value(), v0=v->verticalScrollBar()->value();
  mouse(vp,QEvent::MouseButtonPress,bg,Qt::LeftButton);
  for(int i=1;i<=10;++i) mouse(vp,QEvent::MouseMove,bg-QPoint(10*i,10*i),Qt::LeftButton);
  mouse(vp,QEvent::MouseButtonRelease,bg-QPoint(100,100),Qt::NoButton);
  std::printf("scroll h %d->%d v %d->%d range h[%d,%d]\n",h0,v->horizontalScrollBar()->value(),v0,v->verticalScrollBar()->value(),v->horizontalScrollBar()->minimum(),v->horizontalScrollBar()->maximum());
  std::printf("core moved by drag: %d\n", core->pos()!=corePos);
  wait(100); shot(panel,"3_after_drag.bmp");
  // click core
  QPoint cp=v->mapFromScene(core->sceneBoundingRect().center());
  mouse(vp,QEvent::MouseButtonPress,cp,Qt::LeftButton);mouse(vp,QEvent::MouseButtonRelease,cp,Qt::NoButton); wait(50);
  std::printf("clicked=%s clicks=%d core selected=%d core moved=%d\n",clicked.c_str(),clicks,core->isSelected(),core->pos()!=corePos);
  shot(panel,"4_clicked_core.bmp");
  // zoom far in then select util
  for(int i=0;i<8;++i) QApplication::sendEvent(vp,&up);
  int before=clicks; panel.select_target("util"); wait(100);
  auto* util=panel.scene().node("util");
  QPointF centerScene=v->mapToScene(vp->rect().center());
  std::printf("util selected=%d core selected=%d center=(%.1f,%.1f) util=(%.1f,%.1f) extra clicks=%d\n",util->isSelected(),core->isSelected(),centerScene.x(),centerScene.y(),util->sceneBoundingRect().center().x(),util->sceneBoundingRect().center().y(),clicks-before);
  shot(panel,"5_select_util.bmp");
  // new model replaces
  panel.show_project(Project{{Directory{.source_path="."}},{Target{.name="solo",.type=TargetType::SharedLibrary}}});
  std::printf("after new model items=%lld\n",(long long)panel.scene().items().size());
  return 0;
}
