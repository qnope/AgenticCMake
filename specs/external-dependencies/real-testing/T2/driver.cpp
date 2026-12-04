#include <iostream>
#include "loader/project_loader.h"
#include "loader/file_api_reply.h"
#include "model/project.h"
using namespace agentic_cmake;
static const char* type_name(model::TargetType t){
  switch(t){case model::TargetType::Executable:return "Executable";case model::TargetType::StaticLibrary:return "StaticLibrary";
  case model::TargetType::SharedLibrary:return "SharedLibrary";case model::TargetType::ModuleLibrary:return "ModuleLibrary";
  case model::TargetType::ObjectLibrary:return "ObjectLibrary";case model::TargetType::InterfaceLibrary:return "InterfaceLibrary";
  default:return "Utility";}}
int main(int argc,char**argv){
  if(argc<3){std::cerr<<"usage: driver load <src> [build] | reply <build>\n";return 2;}
  std::string mode=argv[1];
  model::Project p;
  if(mode=="load"){
    std::optional<std::filesystem::path> b; if(argc>3) b=argv[3];
    auto r=loader::load_project(argv[2],b); if(!r){std::cout<<"ERROR: "<<r.error()<<"\n";return 1;} p=r->project;
    std::cout<<"build folder: "<<r->build_folder<<"\n";
  } else { auto r=loader::read_file_api_reply(argv[2]); if(!r){std::cout<<"ERROR: "<<r.error()<<"\n";return 1;} p=*r; }
  std::cout<<"DIRECTORIES\n";
  for(std::size_t i=0;i<p.directories().size();++i){auto&d=p.directories()[i];std::cout<<"  ["<<i<<"] "<<d.source_path<<" external="<<d.external<<" targets:";for(auto&t:d.targets)std::cout<<" "<<t;std::cout<<"\n";}
  std::cout<<"TARGETS\n";
  for(auto&t:p.targets()){std::cout<<"  "<<t.name<<" type="<<type_name(t.type)<<" dir="<<t.directory<<" external="<<t.external<<" deps:";for(auto&d:t.dependencies)std::cout<<" "<<d;std::cout<<"\n";}
}
