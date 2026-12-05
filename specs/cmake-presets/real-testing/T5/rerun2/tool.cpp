#include "presets/preset_references.h"
#include "presets/presets_file.h"
#include <fstream>
#include <iostream>
#include <sstream>
#include <map>
using namespace agentic_cmake::presets;
static const std::map<std::string, PresetKind> kinds{{"configure",PresetKind::Configure},{"build",PresetKind::Build},{"test",PresetKind::Test},{"package",PresetKind::Package},{"workflow",PresetKind::Workflow}};
static const char* kname(PresetKind k){ for(auto&[n,v]:kinds) if(v==k) return n.c_str(); return "?"; }
int main(int argc, char** argv){
  if(argc<5){std::cerr<<"usage: tool rename|refs|delete <file> <kind> <name> [new]\n";return 2;}
  std::string op=argv[1], file=argv[2]; PresetKind kind=kinds.at(argv[3]); std::string name=argv[4];
  std::ifstream in(file); std::stringstream ss; ss<<in.rdbuf(); std::string text=ss.str(); in.close();
  if(op=="refs"){ auto r=preset_references(text,kind,name); if(!r){std::cout<<"ERROR: "<<r.error()<<"\n";return 1;}
    std::cout<<r->size()<<" reference(s)\n"; for(auto& p:*r) std::cout<<"  "<<kname(p.kind)<<" "<<p.name<<"\n"; return 0;}
  std::expected<std::string,std::string> res = op=="rename" ? rename_preset(text,kind,name,argv[5]) : delete_preset(text,kind,name);
  if(!res){std::cout<<"ERROR: "<<res.error()<<"\n";return 1;}
  std::ofstream(file)<<*res; std::cout<<"OK, written "<<file<<"\n"; return 0;}
