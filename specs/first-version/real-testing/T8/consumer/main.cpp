#include <filesystem>
#include <iostream>
#include <string>
#include <vector>
import agentic_cmake.cmake.cmake_cache;
import agentic_cmake.cmake.configure_command;
import agentic_cmake.cmake.configure_runner;
using namespace agentic_cmake::cmake;
void show(const ConfigureCommand& c){std::cout<<"program=["<<c.program<<"] args=";for(auto&a:c.arguments)std::cout<<"["<<a<<"]";std::cout<<"\n";}
void run(const ConfigureCommand& c){show(c);auto r=run_configure(c);std::cout<<(r?"SUCCESS":"FAILURE")<<"\n---output---\n"<<(r?*r:r.error())<<"\n------------\n";}
int main(int argc,char**argv){
  std::string mode=argv[1];
  if(mode=="source") run(configure_command_for_source(argv[2]));
  else if(mode=="build"){ std::vector<CacheEntry> cache; CacheEntry e{}; e.name="CMAKE_COMMAND"; e.value=argv[3]; cache.push_back(e); run(configure_command_for_build(argv[2],cache)); }
  else if(mode=="raw"){ ConfigureCommand c{argv[2],{}}; for(int i=3;i<argc;++i)c.arguments.push_back(argv[i]); run(c);} }
