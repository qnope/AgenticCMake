#include <cstdio>
#include <string>
import agentic_cmake.model.project;
import agentic_cmake.cmake.file_api_reply;
using namespace agentic_cmake;
static const char* type_name(model::TargetType t){
  const char* n[]={"EXECUTABLE","STATIC_LIBRARY","SHARED_LIBRARY","MODULE_LIBRARY","OBJECT_LIBRARY","INTERFACE_LIBRARY","UTILITY"};
  return n[static_cast<int>(t)];}
int main(int argc,char**argv){
  auto r=cmake::read_file_api_reply(argv[1]);
  if(!r){std::printf("ERROR: %s\n",r.error().c_str());return 1;}
  const auto& d=r->directories();
  for(std::size_t i=0;i<d.size();++i){
    std::printf("dir[%zu] %s parent=%s subdirs=",i,d[i].source_path.c_str(),d[i].parent?std::to_string(*d[i].parent).c_str():"none");
    for(auto s:d[i].subdirectories) std::printf("%zu ",s);
    std::printf("targets=");for(auto&t:d[i].targets) std::printf("%s ",t.c_str());std::printf("\n");}
  for(auto&t:r->targets()){
    std::printf("target %s %s dir=%zu deps=",t.name.c_str(),type_name(t.type),t.directory);
    for(auto&x:t.dependencies) std::printf("%s ",x.c_str());
    std::printf("def=%s:%d\n",t.definition_file.c_str(),t.definition_line);}
}
