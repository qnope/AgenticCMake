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
  std::string v2 = "{\n  \"version\": 2,\n  \"vendor\": {\"example.com/tool\": {\"a\": 1}},\n  \"configurePresets\": [\n    {\n      \"name\": \"cfg\",\n      \"generator\": \"Ninja\",\n      \"binaryDir\": \"${sourceDir}/build\",\n      \"vendor\": {\"me\": true}\n    }\n  ]\n}\n";
  put(out/"v2-orig/CMakePresets.json", v2);
  std::string b = must("v2: set binaryDir", apply_field_change(v2, {PresetKind::Configure,"cfg",{"binaryDir"},Json("${sourceDir}/out")}));
  put(out/"v2-binaryDir/CMakePresets.json", b);
  put(out/"v2-toolchain/CMakePresets.json", must("v2: set toolchainFile", apply_field_change(b, {PresetKind::Configure,"cfg",{"toolchainFile"},Json("${sourceDir}/tc.cmake")})));
  put(out/"v2-condition/CMakePresets.json", must("v2: set condition", apply_field_change(v2, {PresetKind::Configure,"cfg",{"condition"},Json::parse(R"({"type":"const","value":true})")})));
  put(out/"v2-package/CMakePresets.json", must("v2: add package", add_preset(v2, PresetKind::Package, "p")));
  put(out/"v2-workflow/CMakePresets.json", must("v2: add workflow", add_preset(v2, PresetKind::Workflow, "w")));
  put(out/"v2-build/CMakePresets.json", must("v2: add build", add_preset(v2, PresetKind::Build, "b")));
  std::string v1 = "{\n  \"version\": 1,\n  \"configurePresets\": [\n    {\"name\": \"cfg\", \"generator\": \"Ninja\", \"binaryDir\": \"${sourceDir}/b\", \"hidden\": true},\n    {\"name\": \"cfg2\", \"generator\": \"Ninja\", \"binaryDir\": \"${sourceDir}/b2\"}\n  ]\n}\n";
  put(out/"v1-orig/CMakePresets.json", v1);
  put(out/"v1-test/CMakePresets.json", must("v1: add test", add_preset(v1, PresetKind::Test, "t")));
  put(out/"v1-cfg/CMakePresets.json", must("v1: add configure", add_preset(v1, PresetKind::Configure, "c3")));
}
