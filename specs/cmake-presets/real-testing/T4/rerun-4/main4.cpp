#include "presets/preset_edits.h"
#include <fstream>
#include <iostream>
#include <filesystem>
using namespace agentic_cmake::presets;
namespace fs = std::filesystem;
static void put(const fs::path& p, const std::string& t){ fs::create_directories(p.parent_path()); std::ofstream(p)<<t;
  std::ofstream(p.parent_path()/"CMakeLists.txt")<<"cmake_minimum_required(VERSION 3.20)\nproject(x NONE)\n"; }
static std::string must(const char* w, EditResult r){ if(!r){std::cout<<w<<": REFUSED: "<<r.error()<<"\n";return {};} std::cout<<w<<": ok\n"; return *r; }
int main(int, char** argv){
  fs::path out = argv[1];
  put(out/"empty-build/CMakePresets.json", must("empty: add build b", add_preset("", PresetKind::Build, "b")));
  put(out/"empty-test/CMakePresets.json", must("empty: add test t", add_preset("", PresetKind::Test, "t")));
  put(out/"empty-package/CMakePresets.json", must("empty: add package p", add_preset("", PresetKind::Package, "p")));
  std::string v2 = "{\n  \"version\": 2,\n  \"vendor\": {\"example.com/tool\": {\"a\": 1}},\n  \"configurePresets\": [\n    {\n      \"name\": \"cfg\",\n      \"generator\": \"Ninja\",\n      \"binaryDir\": \"${sourceDir}/build\",\n      \"vendor\": {\"me\": 5}\n    }\n  ]\n}\n";
  put(out/"a1-v2-orig/CMakePresets.json", v2);
  std::string b = must("v2: set binaryDir", apply_field_change(v2, {PresetKind::Configure,"cfg",{"binaryDir"},Json("${sourceDir}/out")}));
  put(out/"a1-v2-binaryDir/CMakePresets.json", b);
  put(out/"a1-v2-toolchain/CMakePresets.json", must("v2: set toolchainFile", apply_field_change(b, {PresetKind::Configure,"cfg",{"toolchainFile"},Json("${sourceDir}/tc.cmake")})));
  put(out/"v2-addcfg/CMakePresets.json", must("v2: add configure c2", add_preset(v2, PresetKind::Configure, "c2")));
  std::string cv = "{\n  \"version\": 3,\n  \"configurePresets\": [{\"name\": \"a\", \"binaryDir\": \"${sourceDir}/a\", \"cacheVariables\": {\"X\": \"1\"}, \"vendor\": {\"z\": 1}}]\n}\n";
  put(out/"cv-remove-last/CMakePresets.json", must("remove last cacheVariables entry", apply_field_change(cv, {PresetKind::Configure,"a",{"cacheVariables","X"},std::nullopt})));
  put(out/"cv-set-bool/CMakePresets.json", must("set cacheVariables entry object", apply_field_change(cv, {PresetKind::Configure,"a",{"cacheVariables","Y"},Json::parse(R"({"type":"BOOL","value":"ON"})")})));
  put(out/"env-set/CMakePresets.json", must("set environment entry", apply_field_change(cv, {PresetKind::Configure,"a",{"environment","CC"},Json("gcc")})));
}
