#include "presets/preset_edits.h"
#include <fstream>
#include <iostream>
#include <sstream>
#include <filesystem>
using namespace agentic_cmake::presets;
namespace fs = std::filesystem;
static std::string slurp(const fs::path& p){ std::ifstream f(p); std::stringstream s; s<<f.rdbuf(); return s.str(); }
static void put(const fs::path& p, const std::string& t){ fs::create_directories(p.parent_path()); std::ofstream(p)<<t; }
static std::string must(const char* what, EditResult r){
  if(!r){ std::cout<<what<<": REFUSED: "<<r.error()<<"\n"; return {}; }
  std::cout<<what<<": ok\n"; return *r;
}
int main(int argc, char** argv){
  fs::path out = argv[1]; fs::path repo = argv[2];
  // 1. repo copy: add a configure, build, test, package, workflow preset + field edits
  std::string t = slurp(repo);
  put(out/"repo-orig/CMakePresets.json", t);
  t = must("add configure mycfg", add_preset(t, PresetKind::Configure, "mycfg"));
  t = must("add build mybuild", add_preset(t, PresetKind::Build, "mybuild"));
  t = must("add test mytest", add_preset(t, PresetKind::Test, "mytest"));
  t = must("add package mypkg", add_preset(t, PresetKind::Package, "mypkg"));
  t = must("add workflow mywf", add_preset(t, PresetKind::Workflow, "mywf"));
  auto dup = add_preset(t, PresetKind::Configure, "debug");
  std::cout<<"dup configure debug: "<<(dup? "ACCEPTED (bad)" : "refused: "+dup.error())<<"\n";
  auto dup2 = add_preset(t, PresetKind::Build, "debug");
  std::cout<<"dup build debug (exists in build?): "<<(dup2? "accepted" : "refused: "+dup2.error())<<"\n";
  put(out/"repo-edited/CMakePresets.json", t);
  // field edits on repo copy, one file each for minimal diffs
  std::string o = slurp(repo);
  put(out/"repo-f1/CMakePresets.json", must("set debug binaryDir", apply_field_change(o, {PresetKind::Configure,"debug",{"binaryDir"},Json("${sourceDir}/out/dbg")})));
  put(out/"repo-f2/CMakePresets.json", must("remove debug displayName", apply_field_change(o, {PresetKind::Configure,"debug",{"displayName"},std::nullopt})));
  put(out/"repo-f3/CMakePresets.json", must("set debug cacheVariables FOO", apply_field_change(o, {PresetKind::Configure,"debug",{"cacheVariables","FOO"},Json("BAR")})));
  put(out/"repo-f4/CMakePresets.json", must("remove debug cacheVariables CMAKE_BUILD_TYPE", apply_field_change(o, {PresetKind::Configure,"debug",{"cacheVariables","CMAKE_BUILD_TYPE"},std::nullopt})));
  put(out/"repo-f5/CMakePresets.json", must("set test environment CC", apply_field_change(o, {PresetKind::Configure,"test",{"environment","CC"},Json("gcc")})));
  put(out/"repo-f6/CMakePresets.json", must("remove test environment CC from f5", apply_field_change(slurp(out/"repo-f5/CMakePresets.json"), {PresetKind::Configure,"test",{"environment","CC"},std::nullopt})));
  auto unk = apply_field_change(o, {PresetKind::Configure,"nope",{"binaryDir"},Json("x")});
  std::cout<<"unknown preset: "<<(unk? "ACCEPTED (bad)" : "refused: "+unk.error())<<"\n";
  // 2. empty / missing text
  put(out/"empty-wf/CMakePresets.json", must("empty: add workflow ci", add_preset("", PresetKind::Workflow, "ci")));
  std::string e = must("empty: add configure dev", add_preset("", PresetKind::Configure, "dev"));
  e = must("then add workflow ci", add_preset(e, PresetKind::Workflow, "ci"));
  e = must("then add build b", add_preset(e, PresetKind::Build, "b"));
  put(out/"empty-cfg/CMakePresets.json", e);
  put(out/"empty-field/CMakePresets.json", must("empty: field change dev binaryDir", apply_field_change("", {PresetKind::Configure,"dev",{"binaryDir"},Json("${sourceDir}/b")})));
  // 3. version 2 file
  std::string v2 = "{\n  \"version\": 2,\n  \"x-unknown\": {\"a\": 1},\n  \"configurePresets\": [\n    {\n      \"name\": \"cfg\",\n      \"generator\": \"Ninja\",\n      \"binaryDir\": \"${sourceDir}/build\",\n      \"vendor\": {\"me\": true}\n    }\n  ]\n}\n";
  put(out/"v2-orig/CMakePresets.json", v2);
  std::string v2b = must("v2: set binaryDir", apply_field_change(v2, {PresetKind::Configure,"cfg",{"binaryDir"},Json("${sourceDir}/out")}));
  put(out/"v2-binaryDir/CMakePresets.json", v2b);
  put(out/"v2-toolchain/CMakePresets.json", must("v2: set toolchainFile", apply_field_change(v2b, {PresetKind::Configure,"cfg",{"toolchainFile"},Json("${sourceDir}/tc.cmake")})));
  put(out/"v2-condition/CMakePresets.json", must("v2: set condition", apply_field_change(v2, {PresetKind::Configure,"cfg",{"condition"},Json::parse(R"({"type":"const","value":true})")})));
  put(out/"v2-package/CMakePresets.json", must("v2: add package", add_preset(v2, PresetKind::Package, "p")));
  put(out/"v2-build/CMakePresets.json", must("v2: add build", add_preset(v2, PresetKind::Build, "b")));
  std::string v1 = "{\n  \"version\": 1,\n  \"configurePresets\": [\n    {\"name\": \"cfg\", \"binaryDir\": \"${sourceDir}/b\", \"hidden\": true},\n    {\"name\": \"cfg2\", \"binaryDir\": \"${sourceDir}/b2\"}\n  ]\n}\n";
  put(out/"v1-orig/CMakePresets.json", v1);
  put(out/"v1-test/CMakePresets.json", must("v1: add test (first non-hidden cfg2)", add_preset(v1, PresetKind::Test, "t")));
  auto bad = add_preset("{ not json", PresetKind::Configure, "x");
  std::cout<<"invalid text: "<<(bad? "ACCEPTED: "+*bad : "refused: "+bad.error())<<"\n";
}
