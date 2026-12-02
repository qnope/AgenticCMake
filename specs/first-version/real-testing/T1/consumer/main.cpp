import agentic_cmake.model.project;
#include <cstdio>
using namespace agentic_cmake::model;
int main(){
  Project p({{".",{}, {1},{"app"}},{"lib",0,{},{"core"}}},
            {{"app",TargetType::Executable,0,{"core"},"CMakeLists.txt",7},
             {"core",TargetType::StaticLibrary,1,{},"lib/CMakeLists.txt",3}});
  for(auto&d:p.directories()) std::printf("dir %s parent=%d subs=%zu targets=%zu\n",d.source_path.c_str(),d.parent?(int)*d.parent:-1,d.subdirectories.size(),d.targets.size());
  auto a=p.find_target("app"); std::printf("app type=%d dir=%zu dep=%s %s:%d\n",(int)a->type,a->directory,a->dependencies[0].c_str(),a->definition_file.c_str(),a->definition_line);
  std::printf("unknown found=%d\n",(int)p.find_target("nope").has_value());
}
