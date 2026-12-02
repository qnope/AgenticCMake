#include <QCoreApplication>
#include <cstdio>
import agentic_cmake.cmake.cmake_cache;
import agentic_cmake.model.variables_model;
using namespace agentic_cmake;
static void dump(const char* t, model::VariablesModel& m){
  std::printf("== %s: rows=%d cols=%d\n", t, m.rowCount(), m.columnCount());
  for(int c=0;c<m.columnCount();++c) std::printf(" H%d=%s", c, qPrintable(m.headerData(c,Qt::Horizontal,Qt::DisplayRole).toString()));
  std::printf("\n");
  for(int r=0;r<m.rowCount();++r){ for(int c=0;c<3;++c) std::printf(" [%s]", qPrintable(m.data(m.index(r,c)).toString()));
    std::printf(" tip=[%s] tip(col2)=[%s]\n", qPrintable(m.data(m.index(r,0),Qt::ToolTipRole).toString()), qPrintable(m.data(m.index(r,2),Qt::ToolTipRole).toString()));}
}
int main(int argc,char**argv){
  QCoreApplication app(argc,argv);
  model::VariablesModel m;
  m.set_entries({{"CMAKE_BUILD_TYPE","STRING","Debug","Build type",false},
                 {"cmake_build_parallel","STRING","8","Parallel jobs",true},
                 {"CMAKE_CXX_COMPILER","FILEPATH","/usr/bin/c++","C++ compiler",true},
                 {"MY_OPTION","BOOL","ON","My option",false}});
  dump("all, no advanced", m);
  m.set_name_filter("cmake_b"); dump("filter cmake_b", m);
  m.set_show_advanced(true); dump("filter cmake_b + advanced", m);
  m.set_show_advanced(false); dump("advanced off again", m);
  m.set_name_filter(""); m.set_show_advanced(true); dump("no filter + advanced", m);
}
