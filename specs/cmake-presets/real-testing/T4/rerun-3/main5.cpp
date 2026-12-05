#include "presets/presets_version.h"
#include <nlohmann/json.hpp>
#include <iostream>
using namespace agentic_cmake::presets;
int main(){
  for (auto k : {"configurePresets","buildPresets","testPresets","toolchainFile","condition","include","packagePresets","workflowPresets","binaryDir"})
    std::cout<<k<<" -> "<<version_needed_by(k)<<"\n";
  std::cout<<with_version_at_least(Json::parse(R"({"version":3,"include":[]})"),4).dump()<<"\n";
  std::cout<<with_version_at_least(Json::parse(R"({"version":7})"),4).dump()<<"\n";
  std::cout<<with_version_at_least(Json::parse(R"({"configurePresets":[]})"),4).dump()<<"\n";
}
