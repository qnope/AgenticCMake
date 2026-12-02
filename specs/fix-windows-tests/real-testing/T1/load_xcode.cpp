#include "model/project_loader.h"
#include <iostream>
using namespace agentic_cmake;
int main(int argc,char**argv){
  auto r=model::load_project(argv[1], std::filesystem::path{argv[2]});
  if(!r){std::cout<<"ERROR: "<<r.error()<<"\n";return 1;}
  for(auto&t:r->project.targets()){std::cout<<t.name<<" ->";for(auto&d:t.dependencies)std::cout<<" "<<d;std::cout<<"\n";}
}
