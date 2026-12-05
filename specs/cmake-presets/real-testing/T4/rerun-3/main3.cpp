#include "presets/preset_edits.h"
#include <fstream>
#include <iostream>
#include <filesystem>
using namespace agentic_cmake::presets;
namespace fs = std::filesystem;
static void put(const fs::path& p, const std::string& t){ fs::create_directories(p.parent_path()); std::ofstream(p)<<t;
  std::ofstream(p.parent_path()/"CMakeLists.txt")<<"cmake_minimum_required(VERSION 3.20)\nproject(x NONE)\n"; }
static std::string must(const char* w, EditResult r){ if(!r){std::cout<<w<<": REFUSED: "<<r.error()<<"\n";return {};} std::cout<<w<<": ok\n"; return *r; }
static void refused(const char* w, EditResult r){ std::cout<<w<<": "<<(r? "ACCEPTED:\n"+*r : "refused: "+r.error())<<"\n"; }
int main(int, char** argv){
  fs::path out = argv[1];
  // A1 part 1
  refused("empty: add workflow ci directly", add_preset("", PresetKind::Workflow, "ci"));
  std::string e = must("empty: add configure dev", add_preset("", PresetKind::Configure, "dev"));
  put(out/"a1-dev/CMakePresets.json", e);
  e = must("then add workflow ci", add_preset(e, PresetKind::Workflow, "ci"));
  put(out/"a1-ci/CMakePresets.json", e);
  // workflow when only hidden configure presets
  std::string hid = "{\n  \"version\": 6,\n  \"configurePresets\": [\n    {\"name\": \"base\", \"hidden\": true, \"generator\": \"Ninja\", \"binaryDir\": \"${sourceDir}/b\"}\n  ]\n}\n";
  refused("only hidden configure: add workflow", add_preset(hid, PresetKind::Workflow, "w"));
  put(out/"hidden-build/CMakePresets.json", must("only hidden configure: add build", add_preset(hid, PresetKind::Build, "b")));
  // A1 part 2 / 3
  std::string v2 = "{\n  \"version\": 2,\n  \"vendor\": {\"example.com/tool\": {\"a\": 1}},\n  \"configurePresets\": [\n    {\n      \"name\": \"cfg\",\n      \"generator\": \"Ninja\",\n      \"binaryDir\": \"${sourceDir}/build\",\n      \"x-unknown\": 5\n    }\n  ]\n}\n";
  put(out/"a1-v2-orig/CMakePresets.json", v2);
  std::string b = must("v2: set binaryDir", apply_field_change(v2, {PresetKind::Configure,"cfg",{"binaryDir"},Json("${sourceDir}/out")}));
  put(out/"a1-v2-binaryDir/CMakePresets.json", b);
  put(out/"a1-v2-toolchain/CMakePresets.json", must("v2: set toolchainFile", apply_field_change(b, {PresetKind::Configure,"cfg",{"toolchainFile"},Json("${sourceDir}/tc.cmake")})));
  // decision 3: new configure preset raises version <3 to 3
  put(out/"v2-addcfg/CMakePresets.json", must("v2: add configure c2", add_preset(v2, PresetKind::Configure, "c2")));
  std::string v1 = "{\n  \"version\": 1,\n  \"configurePresets\": [\n    {\"name\": \"cfg\", \"generator\": \"Ninja\", \"binaryDir\": \"${sourceDir}/b\"}\n  ]\n}\n";
  put(out/"v1-addcfg/CMakePresets.json", must("v1: add configure c2", add_preset(v1, PresetKind::Configure, "c2")));
  std::string v5 = "{\n  \"version\": 5,\n  \"configurePresets\": []\n}\n";
  put(out/"v5-addcfg/CMakePresets.json", must("v5: add configure c", add_preset(v5, PresetKind::Configure, "c")));
  std::string v8 = "{\n  \"version\": 8,\n  \"configurePresets\": [{\"name\": \"a\", \"binaryDir\": \"${sourceDir}/a\"}]\n}\n";
  put(out/"v8-addwf/CMakePresets.json", must("v8: add workflow", add_preset(v8, PresetKind::Workflow, "w")));
  // field edit that removes the last cacheVariables entry
  std::string cv = "{\n  \"version\": 3,\n  \"configurePresets\": [{\"name\": \"a\", \"binaryDir\": \"${sourceDir}/a\", \"cacheVariables\": {\"X\": \"1\"}, \"zzz\": 1}]\n}\n";
  put(out/"cv-remove-last/CMakePresets.json", must("remove last cacheVariables entry", apply_field_change(cv, {PresetKind::Configure,"a",{"cacheVariables","X"},std::nullopt})));
  put(out/"cv-set-bool/CMakePresets.json", must("set cacheVariables entry object", apply_field_change(cv, {PresetKind::Configure,"a",{"cacheVariables","Y"},Json::parse(R"({"type":"BOOL","value":"ON"})")})));
}
