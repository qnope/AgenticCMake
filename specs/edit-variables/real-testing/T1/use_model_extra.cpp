#include <cstdio>
#include <QCoreApplication>
#include "cmake/cmake_cache.h"
#include "model/variables_model.h"
using namespace agentic_cmake;
int main(int argc,char**argv){
  QCoreApplication app(argc,argv);
  auto cache = cmake::read_cmake_cache(argv[1]);
  model::VariablesModel m(*cache);
  m.set_name_filter("flav");
  std::printf("filtered rows=%d row0=%s\n", m.rowCount(), m.index(0,0).data().toString().toStdString().c_str());
  m.setData(m.index(0,1),"Release",Qt::EditRole);
  for(auto& c:m.changes()) std::printf("change: %s:%s=%s\n",c.name.c_str(),c.type.c_str(),c.value.c_str());
  m.set_name_filter("");
  std::printf("has_changes before set_entries=%d\n", m.has_changes());
  m.set_entries(*cmake::read_cmake_cache(argv[1]));
  std::printf("has_changes after set_entries=%d changes=%zu\n", m.has_changes(), m.changes().size());
  auto bad = cmake::read_cmake_cache("/nonexistent/CMakeCache.txt");
  std::printf("missing file error: %s\n", bad ? "none" : bad.error().c_str());
}
