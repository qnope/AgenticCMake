#include <QApplication>
#include <QLineEdit>
#include <QListView>
#include <QStringListModel>
#include <QMainWindow>
#include <QDockWidget>
#include <QSplitter>
#include <QPushButton>
#include <QVBoxLayout>
#include <cstdio>
#include <QToolButton>
#include <QCheckBox>
#include <QComboBox>
#include <QTableView>
#include <QStandardItemModel>
#include <QHeaderView>
#include <QAbstractItemView>
#include <QTimer>
#include <QThread>
#include <QStyle>
import std;
import agentic_cmake.gui.palette;
import agentic_cmake.gui.theme;
using namespace agentic_cmake::gui;
static int fails=0;
static void check(const char* what, QColor got, Color exp){
  QColor e(exp.red,exp.green,exp.blue); bool ok=got==e;
  std::printf("  %-16s got %s expected %s %s\n",what,qPrintable(got.name()),qPrintable(e.name()),ok?"OK":"FAIL"); if(!ok)++fails;}
int main(int argc,char**argv){
  QApplication app(argc,argv); app.setStyle(application_style()); std::printf("style=%s\n",qPrintable(app.style()->name()));
  for(const auto& p: built_in_palettes()){
    std::printf("== %.*s\n",(int)p.id.size(),p.id.data());
    QPalette q=to_qpalette(p);
    check("Window",q.color(QPalette::Active,QPalette::Window),p.window);
    check("Base",q.color(QPalette::Active,QPalette::Base),p.base);
    check("Text",q.color(QPalette::Active,QPalette::Text),p.text);
    check("WindowText",q.color(QPalette::Active,QPalette::WindowText),p.text);
    check("Highlight",q.color(QPalette::Active,QPalette::Highlight),p.selection);
    check("Disabled Text",q.color(QPalette::Disabled,QPalette::Text),p.muted);
    QString s=to_stylesheet(p);
    QString b=QColor(p.border.red,p.border.green,p.border.blue).name(), a=QColor(p.accent.red,p.accent.green,p.accent.blue).name();
    bool sb=s.contains(b,Qt::CaseInsensitive), sa=s.contains(a,Qt::CaseInsensitive);
    std::printf("  stylesheet border %s %s, accent %s %s\n%s",qPrintable(b),sb?"OK":"FAIL",qPrintable(a),sa?"OK":"FAIL",qPrintable(s));
    if(!sb||!sa)++fails;
    app.setPalette(q); app.setStyleSheet(s);
    QMainWindow w; w.resize(760,420);
    auto* split=new QSplitter; auto* le=new QLineEdit("line edit"); auto* lv=new QListView;
    auto* m=new QStringListModel({"app","core","utils"},lv); lv->setModel(m); lv->setCurrentIndex(m->index(1));
    auto* dis=new QLineEdit("disabled"); dis->setEnabled(false);
    auto* left=new QWidget; auto* l=new QVBoxLayout(left); l->addWidget(le); l->addWidget(dis); l->addWidget(new QPushButton("Push button"));
    auto* tb=new QToolButton; tb->setText("Tool button"); l->addWidget(tb);
    auto* cb=new QCheckBox("Check box"); cb->setChecked(true); l->addWidget(cb);
    auto* combo=new QComboBox; combo->addItems({"Debug","Release","RelWithDebInfo"}); l->addWidget(combo);
    auto* tv=new QTableView; auto* sm=new QStandardItemModel(3,2,tv); sm->setHorizontalHeaderLabels({"Name","Value"});
    for(int r=0;r<3;++r){sm->setItem(r,0,new QStandardItem(QString("VAR_%1").arg(r)));sm->setItem(r,1,new QStandardItem("ON"));}
    tv->setModel(sm); tv->selectRow(0);
    split->addWidget(left); split->addWidget(lv); split->addWidget(tv); w.setCentralWidget(split);
    auto* d=new QDockWidget("Dock"); d->setWidget(new QListView); w.addDockWidget(Qt::RightDockWidgetArea,d);
    w.show(); app.processEvents(); le->setFocus(); app.processEvents();
    QString base=QString("/Users/amorrier/Programmation/AgenticCMake/.worktrees/look-and-feel-ci/T2/specs/look-and-feel-ci/real-testing/T2/shot_%1").arg(QString::fromLatin1(p.id.data(),p.id.size()));
    {QPixmap px=w.grab(); std::printf("  grab %dx%d saved=%d\n",px.width(),px.height(),px.save(base+".png")||px.save(base+".bmp"));}
    combo->showPopup(); for(int i=0;i<20;++i){app.processEvents(); QThread::msleep(20);}
    {QWidget* pop=combo->view()->window(); QPixmap px=pop->grab(); std::printf("  popup %dx%d saved=%d\n",px.width(),px.height(),px.save(base+"_popup.png")||px.save(base+"_popup.bmp"));}
    combo->hidePopup(); app.processEvents();
  }
  std::printf("fails=%d\n",fails); return fails?1:0;
}
