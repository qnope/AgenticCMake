#include <cstdio>
#include <QCoreApplication>
#include <QStringList>
#include "cmake/cmake_cache.h"
#include "model/variables_model.h"
using namespace agentic_cmake;
static std::string sv(const QVariant& v){ if(!v.isValid()) return "<none>"; return v.toString().toStdString(); }
#define s(v) sv(v).c_str()
static int find(const model::VariablesModel& m, const char* n){ for(int r=0;r<m.rowCount();++r) if(m.index(r,0).data().toString()==n) return r; return -1; }
static void dump(const model::VariablesModel& m, const char* title){
  std::printf("== %s (has_changes=%d)\n", title, m.has_changes());
  for(int r=0;r<m.rowCount();++r){
    auto v=m.index(r,1);
    std::printf("  %-22s value=%-16s type=%-8s font[name,value,type]=%s,%s,%s check=%s choices=[%s] flags[name,value,type]=%d,%d,%d\n",
      s(m.index(r,0).data()), s(v.data()), s(m.index(r,2).data()),
      s(m.index(r,0).data(Qt::FontRole)), s(v.data(Qt::FontRole)), s(m.index(r,2).data(Qt::FontRole)),
      v.data(Qt::CheckStateRole).isValid()? s(v.data(Qt::CheckStateRole)) : "-",
      v.data(model::VariablesModel::ChoicesRole).toStringList().join(";").toStdString().c_str(),
      (int)m.index(r,0).flags(), (int)v.flags(), (int)m.index(r,2).flags());
  }
  for(auto& c: m.changes()) std::printf("  change: %s:%s=%s\n", c.name.c_str(), c.type.c_str(), c.value.c_str());
}
int main(int argc,char**argv){
  QCoreApplication app(argc,argv);
  auto cache = cmake::read_cmake_cache(argv[1]);
  if(!cache){ std::printf("error: %s\n", cache.error().c_str()); return 1; }
  std::printf("entries read: %zu\n", cache->size());
  for(auto& e:*cache){ std::string st; for(auto& x:e.strings) st+=x+"|";
    std::printf("  %s:%s=%s adv=%d strings=%s\n", e.name.c_str(), e.type.c_str(), e.value.c_str(), e.advanced, st.c_str()); }
  model::VariablesModel m(*cache);
  m.set_show_advanced(true);
  std::printf("flags legend: Editable=%d UserCheckable=%d\n",(int)Qt::ItemIsEditable,(int)Qt::ItemIsUserCheckable);
  int changed=0; QObject::connect(&m,&QAbstractItemModel::dataChanged,[&](auto a,auto b,auto){++changed; std::printf("  [dataChanged rows %d-%d cols %d-%d]\n",a.row(),b.row(),a.column(),b.column());});
  dump(m,"loaded");
  int b=find(m,"DEMO_FEATURE"), p=find(m,"DEMO_DATA_DIR"), cc=find(m,"CMAKE_COMMAND");
  std::printf("setData CMAKE_COMMAND edit -> %d\n", m.setData(m.index(cc,1),"x",Qt::EditRole));
  std::printf("setData NAME edit -> %d\n", m.setData(m.index(p,0),"x",Qt::EditRole));
  std::printf("setData BOOL EditRole text -> %d\n", m.setData(m.index(b,1),"OFF",Qt::EditRole));
  std::printf("uncheck BOOL -> %d\n", m.setData(m.index(b,1),Qt::Unchecked,Qt::CheckStateRole));
  std::printf("PATH EditRole before=%s\n", s(m.index(p,1).data(Qt::EditRole)));
  std::printf("edit PATH -> %d\n", m.setData(m.index(p,1),"/srv/new data",Qt::EditRole));
  dump(m,"after uncheck BOOL + edit PATH");
  std::printf("check BOOL back -> %d\n", m.setData(m.index(b,1),Qt::Checked,Qt::CheckStateRole));
  dump(m,"after re-check BOOL (original ON)");
  m.setData(m.index(b,1),Qt::Unchecked,Qt::CheckStateRole);
  m.discard_changes();
  dump(m,"after discard_changes");
  std::printf("dataChanged signals: %d\n", changed);
  // truth table
  for(const char* t: {"ON","on","TRUE","Yes","y","1","OFF","0","NO","","maybe","FALSE"}){
    model::VariablesModel t1(std::vector<cmake::CacheEntry>{{.name="B",.type="BOOL",.value=t}});
    std::printf("BOOL '%s' -> check=%s\n", t, s(t1.index(0,1).data(Qt::CheckStateRole)));
  }
}
