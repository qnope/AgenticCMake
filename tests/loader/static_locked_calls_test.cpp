#include <algorithm>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "loader/declared_settings.h"
#include "loader/static_reader.h"
#include "model/project.h"
#include "model/target_settings.h"
#include "static_reader_test_helpers.h"

namespace agentic_cmake::loader {
namespace {

using model::CallLock;
using model::DeclaringCall;
using model::SettingValue;
using model::Visibility;
using Values = std::vector<SettingValue>;
using namespace static_reader_test;

// The call of the value `value` among `values`; a default call when no value holds it.
DeclaringCall call_of(const Values& values, const std::string& value) {
    const auto found = std::ranges::find(values, value, &SettingValue::value);
    EXPECT_NE(found, values.end()) << value;
    return found == values.end() ? DeclaringCall{} : found->call;
}

CallLock lock_of(const Values& values, const std::string& value) {
    return call_of(values, value).lock;
}

// Whether the project has a target `name` whose name and type are editable.
bool editable(const model::Project& project, const std::string& name) {
    const auto found = project.find_target(name);
    return found.has_value() && found->editable;
}

// The acceptance project of B2 and B3 (A1).
const Files LockedCallsFiles{{"CMakeLists.txt", "add_subdirectory(core)\nadd_subdirectory(app)\n"},
                             {"core/CMakeLists.txt", "add_library(core)\n"},
                             {"app/CMakeLists.txt",
                              "add_executable(app main.cpp)\n"
                              "target_link_libraries(app PRIVATE core)\n"
                              "target_compile_definitions(app PRIVATE ${DEFS})\n"
                              "if(CMAKE_SYSTEM_NAME STREQUAL \"Windows\")\n"
                              "  target_sources(app PRIVATE win.cpp)\n"
                              "endif()\n"}};

TEST(StaticLockedCalls, AcceptanceProjectLocksTheDefinitionAndTheConditionalSource) {
    const auto project = read(LockedCallsFiles).project;
    const auto app = target(project, "app");

    EXPECT_EQ(lock_of(app.declared.sources, "main.cpp"), CallLock::None);
    EXPECT_EQ(lock_of(app.declared.links, "core"), CallLock::None);
    EXPECT_EQ(lock_of(app.declared.compile_definitions, "${DEFS}"), CallLock::Written);
    EXPECT_EQ(lock_of(app.declared.sources, "win.cpp"), CallLock::Block);
    EXPECT_TRUE(app.editable);
}

TEST(StaticLockedCalls, EachValueRecordsTheFileAndFirstLineOfItsCall) {
    const auto project = read({{"CMakeLists.txt", "add_subdirectory(app)\n"},
                               {"app/CMakeLists.txt",
                                "add_executable(app main.cpp)\n"
                                "\n"
                                "target_compile_definitions(app PRIVATE\n"
                                "    A\n"
                                "    B)\n"}})
                             .project;
    const auto app = target(project, "app");

    EXPECT_EQ(call_of(app.declared.sources, "main.cpp"), (DeclaringCall{.file = "app/CMakeLists.txt", .line = 1}));
    EXPECT_EQ(call_of(app.declared.compile_definitions, "A"), (DeclaringCall{.file = "app/CMakeLists.txt", .line = 3}));
    EXPECT_EQ(call_of(app.declared.compile_definitions, "B"), (DeclaringCall{.file = "app/CMakeLists.txt", .line = 3}));
}

TEST(StaticLockedCalls, VariableGeneratorExpressionOrAtLocksEveryValueOfItsCall) {
    const auto app = target(read({{"CMakeLists.txt",
                                   "set(DEFS B)\n"
                                   "add_executable(app)\n"
                                   "target_compile_definitions(app PRIVATE A ${DEFS})\n"
                                   "target_compile_options(app PRIVATE -Wall $<$<BOOL:1>:-O0>)\n"
                                   "target_include_directories(app PRIVATE inc @DIR@)\n"
                                   "target_link_libraries(app PRIVATE m)\n"}})
                                .project,
                            "app");

    EXPECT_EQ(lock_of(app.declared.compile_definitions, "A"), CallLock::Written);
    EXPECT_EQ(lock_of(app.declared.compile_definitions, "B"), CallLock::Written);
    EXPECT_EQ(lock_of(app.declared.compile_options, "-Wall"), CallLock::Written);
    EXPECT_EQ(lock_of(app.declared.include_directories, "inc"), CallLock::Written);
    EXPECT_EQ(lock_of(app.declared.links, "m"), CallLock::None);
}

TEST(StaticLockedCalls, CallInsideAnIfForeachWhileFunctionOrMacroBodyIsLocked) {
    const auto app = target(read({{"CMakeLists.txt",
                                   "add_executable(app)\n"
                                   "if(TRUE)\n target_sources(app PRIVATE if_true.cpp)\nendif()\n"
                                   "if(UNIX)\n target_sources(app PRIVATE if_unix.cpp)\nendif()\n"
                                   "foreach(x a)\n target_sources(app PRIVATE foreach.cpp)\nendforeach()\n"
                                   "while(FALSE)\n target_sources(app PRIVATE while.cpp)\nendwhile()\n"
                                   "function(f)\n target_sources(app PRIVATE function.cpp)\nendfunction()\n"
                                   "macro(m)\n target_sources(app PRIVATE macro.cpp)\nendmacro()\n"
                                   "target_sources(app PRIVATE after.cpp)\n"}})
                                .project,
                            "app");

    for (const auto* source : {"if_true.cpp", "if_unix.cpp", "foreach.cpp", "while.cpp", "function.cpp", "macro.cpp"}) {
        EXPECT_EQ(lock_of(app.declared.sources, source), CallLock::Block) << source;
    }
    EXPECT_EQ(lock_of(app.declared.sources, "after.cpp"), CallLock::None);
}

TEST(StaticLockedCalls, TargetSourcesWithAFileSetIsLocked) {
    const auto app = target(read({{"CMakeLists.txt",
                                   "add_library(app)\n"
                                   "target_sources(app PRIVATE a.cpp PUBLIC FILE_SET HEADERS FILES a.h)\n"
                                   "target_sources(app PRIVATE b.cpp)\n"}})
                                .project,
                            "app");

    EXPECT_EQ(lock_of(app.declared.sources, "a.cpp"), CallLock::Written);
    EXPECT_EQ(lock_of(app.declared.sources, "a.h"), CallLock::Written);
    EXPECT_EQ(lock_of(app.declared.sources, "b.cpp"), CallLock::None);
}

TEST(StaticLockedCalls, CallInAnotherFileThanTheDefinitionFileIsLocked) {
    const auto app = target(read({{"CMakeLists.txt",
                                   "add_subdirectory(app)\n"
                                   "target_link_libraries(app PRIVATE m)\n"},
                                  {"app/CMakeLists.txt",
                                   "add_executable(app)\n"
                                   "include(extra.cmake)\n"
                                   "target_compile_definitions(app PRIVATE HERE)\n"},
                                  {"app/extra.cmake", "target_compile_definitions(app PRIVATE INCLUDED)\n"}})
                                .project,
                            "app");

    EXPECT_EQ(lock_of(app.declared.links, "m"), CallLock::OtherFile);
    EXPECT_EQ(call_of(app.declared.links, "m").file, "CMakeLists.txt");
    EXPECT_EQ(lock_of(app.declared.compile_definitions, "INCLUDED"), CallLock::OtherFile);
    EXPECT_EQ(call_of(app.declared.compile_definitions, "INCLUDED").file, "app/extra.cmake");
    EXPECT_EQ(lock_of(app.declared.compile_definitions, "HERE"), CallLock::None);
}

TEST(StaticLockedCalls, NameAndTypeAreEditableForAnUnconditionalAddExecutableOrAddLibrary) {
    const auto project = read({{"CMakeLists.txt",
                                "add_executable(app)\n"
                                "add_library(core STATIC)\n"
                                "add_subdirectory(lib)\n"},
                               {"lib/CMakeLists.txt", "add_library(lib INTERFACE)\n"}})
                             .project;

    EXPECT_TRUE(editable(project, "app"));
    EXPECT_TRUE(editable(project, "core"));
    EXPECT_TRUE(editable(project, "lib"));
}

TEST(StaticLockedCalls, NameAndTypeAreNotEditableForAliasImportedVariableNameConditionOrFunction) {
    const auto project = read({{"CMakeLists.txt",
                                "add_library(core)\n"
                                "add_library(demo::core ALIAS core)\n"
                                "add_library(ext STATIC IMPORTED)\n"
                                "set(NAME tool)\n"
                                "add_executable(${NAME})\n"
                                "if(TRUE)\n add_library(in_if)\nendif()\n"
                                "add_custom_target(docs)\n"
                                "qt_add_executable(gui main.cpp)\n"
                                "target_link_libraries(core PRIVATE ext gui)\n"}})
                             .project;

    ASSERT_TRUE(project.find_target("tool").has_value());
    ASSERT_TRUE(project.find_target("in_if").has_value());
    for (const auto* name : {"demo::core", "ext", "tool", "in_if", "docs", "gui"}) {
        EXPECT_FALSE(editable(project, name)) << name;
    }
}

TEST(StaticLockedCalls, SourcesOfTheAddCallAreValuesOfThisCallLockedUnderTheSameRule) {
    const auto project = read({{"CMakeLists.txt",
                                "set(EXTRA b.cpp)\n"
                                "add_executable(app main.cpp)\n"
                                "add_library(core STATIC core.cpp ${EXTRA})\n"
                                "if(TRUE)\n add_library(in_if in_if.cpp)\nendif()\n"}})
                             .project;

    EXPECT_EQ(call_of(target(project, "app").declared.sources, "main.cpp"),
              (DeclaringCall{.file = "CMakeLists.txt", .line = 2}));
    EXPECT_EQ(lock_of(target(project, "core").declared.sources, "core.cpp"), CallLock::Written);
    EXPECT_EQ(lock_of(target(project, "in_if").declared.sources, "in_if.cpp"), CallLock::Block);
}

TEST(StaticLockedCalls, ProjectLoadedByCMakeTakesTheEditableStateOfTheStaticTarget) {
    const model::Project loaded{{model::Directory{.source_path = ".", .targets = {"app", "gui"}}},
                                {model::Target{.name = "app"}, model::Target{.name = "gui"}}};

    const auto merged = with_declared_settings(loaded, read(LockedCallsFiles).project);

    EXPECT_TRUE(editable(merged, "app"));
    EXPECT_FALSE(editable(merged, "gui"));
    EXPECT_EQ(lock_of(target(merged, "app").declared.compile_definitions, "${DEFS}"), CallLock::Written);
}

// The declared settings of `name` in the project of `files`.
model::TargetSettings declared(const Files& files, const std::string& name) {
    return target(read(files).project, name).declared;
}

TEST(StaticLockedCalls, PrecompiledHeaderOrReuseWithAVariableIsLockedWritten) {
    const Files files{{"CMakeLists.txt", "add_library(core STATIC)\n"
                                         "target_precompile_headers(core PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/pch.h)\n"
                                         "add_executable(app)\n"
                                         "target_precompile_headers(app REUSE_FROM ${CORE})\n"
                                         "add_executable(plain)\n"
                                         "target_precompile_headers(plain REUSE_FROM core)\n"}};

    EXPECT_EQ(lock_of(declared(files, "core").precompile_headers, "${CMAKE_CURRENT_SOURCE_DIR}/pch.h"),
              CallLock::Written);
    EXPECT_EQ(lock_of(declared(files, "app").precompile_reuse, "${CORE}"), CallLock::Written);
    EXPECT_EQ(lock_of(declared(files, "plain").precompile_reuse, "core"), CallLock::None);
}

TEST(StaticLockedCalls, PrecompiledHeaderOrReuseInsideAnIfIsLockedBlock) {
    const Files files{{"CMakeLists.txt", "option(WITH_PCH \"\" ON)\n"
                                         "add_library(core STATIC)\n"
                                         "if(TRUE)\n target_precompile_headers(core PRIVATE in_if.h)\nendif()\n"
                                         "if(WITH_PCH)\n target_precompile_headers(core PRIVATE in_option.h)\nendif()\n"
                                         "target_precompile_headers(core PRIVATE after.h)\n"
                                         "add_executable(app)\n"
                                         "if(WITH_PCH)\n target_precompile_headers(app REUSE_FROM core)\nendif()\n"}};
    const auto core = declared(files, "core");

    EXPECT_EQ(lock_of(core.precompile_headers, "in_if.h"), CallLock::Block);
    EXPECT_EQ(lock_of(core.precompile_headers, "in_option.h"), CallLock::Block);
    EXPECT_EQ(lock_of(core.precompile_headers, "after.h"), CallLock::None);
    EXPECT_EQ(lock_of(declared(files, "app").precompile_reuse, "core"), CallLock::Block);
}

TEST(StaticLockedCalls, PrecompiledHeaderOrReuseInAnotherFileIsLockedOtherFile) {
    const Files files{{"CMakeLists.txt", "add_subdirectory(app)\n"
                                         "target_precompile_headers(core PRIVATE there.h)\n"
                                         "target_precompile_headers(app REUSE_FROM core)\n"},
                      {"app/CMakeLists.txt", "add_library(core STATIC)\nadd_executable(app)\n"}};

    EXPECT_EQ(lock_of(declared(files, "core").precompile_headers, "there.h"), CallLock::OtherFile);
    EXPECT_EQ(call_of(declared(files, "app").precompile_reuse, "core"),
              (DeclaringCall{.file = "CMakeLists.txt", .line = 3, .lock = CallLock::OtherFile}));
}

}  // namespace
}  // namespace agentic_cmake::loader
