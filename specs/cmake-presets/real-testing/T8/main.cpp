#include <QApplication>
#include <QTreeView>
#include <QPixmap>
#include <QFont>
#include <QBrush>
#include <QStyledItemDelegate>
#include <fstream>
#include <iostream>
#include <sstream>
#include "model/presets_list_model.h"
#include "presets/presets_file.h"
using namespace agentic_cmake;
static std::string slurp(const std::string& p){std::ifstream f(p);std::stringstream s;s<<f.rdbuf();return s.str();}
// Delegate that paints the roles as the spec says (grey / bold), to visualize them.
struct RoleDelegate : QStyledItemDelegate {
  using QStyledItemDelegate::QStyledItemDelegate;
  void initStyleOption(QStyleOptionViewItem* o, const QModelIndex& i) const override {
    QStyledItemDelegate::initStyleOption(o, i);
    if (i.data(Qt::ForegroundRole).toBool()) o->palette.setColor(QPalette::Text, Qt::gray);
    if (i.data(Qt::FontRole).toBool()) o->font.setBold(true);
  }
};
static void dump(const QAbstractItemModel& m, const QModelIndex& parent, int depth){
  for(int r=0;r<m.rowCount(parent);++r){auto i=m.index(r,0,parent);
    std::cout<<std::string(depth*2,' ')<<"row "<<r<<": Display='"<<i.data(Qt::DisplayRole).toString().toStdString()
      <<"' Foreground="<<(i.data(Qt::ForegroundRole).isValid()?i.data(Qt::ForegroundRole).toString().toStdString():"<none>")
      <<" Font="<<(i.data(Qt::FontRole).isValid()?i.data(Qt::FontRole).toString().toStdString():"<none>")
      <<" children="<<m.rowCount(i)<<" columns="<<m.columnCount(parent)<<"\n";
    dump(m,i,depth+1);}
}
int main(int argc,char** argv){
  QApplication app(argc,argv);
  std::vector<std::pair<std::string,std::string>> files{{argv[1],slurp(argv[1])}};
  for(int k=2;k<argc;++k) files.push_back({argv[k],slurp(argv[k])});
  std::vector<model::PresetEntry> entries;
  for(auto& [path,text]:files){ auto f=presets::read_presets_file(text);
    if(!f){std::cerr<<"parse error "<<path<<": "<<f.error()<<"\n";return 1;}
    std::cout<<path<<": includes="<<f->includes.size()<<"\n";
    for(auto kind:presets::AllPresetKinds) for(auto& p:f->of(kind)) entries.push_back({kind,p,path});}
  const char* active = std::getenv("ACTIVE"); 
  model::PresetsListModel m(entries, active?active:"test");
  dump(m,{},0);
  auto fi=m.find_preset(presets::PresetKind::Configure,"test");
  std::cout<<"find_preset(Configure,test) valid="<<fi.isValid()<<" display="<<fi.data().toString().toStdString()<<"\n";
  for(int pass=0;pass<2;++pass){
    QTreeView v; v.setModel(&m); if(pass) v.setItemDelegate(new RoleDelegate(&v));
    v.expandAll(); v.resize(420,640); v.show(); app.processEvents();
    v.grab().save(pass? "tree-roles-styled.png":"tree-default.png");
  }
  return 0;
}
