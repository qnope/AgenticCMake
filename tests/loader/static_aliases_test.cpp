#include <string>
#include <vector>

#include <gtest/gtest.h>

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
using namespace static_reader_test;

// The aliases declared for the target `name` of the project read from `files`.
std::vector<SettingValue> aliases_of(const Files& files, const std::string& name) {
    return target(read(files).project, name).declared.aliases;
}

// The lock of the only alias declared for `core` in the project read from `files`.
CallLock lock_of_alias(const Files& files) {
    const auto aliases = aliases_of(files, "core");
    EXPECT_EQ(aliases.size(), 1U);
    return aliases.empty() ? CallLock::None : aliases.front().call.lock;
}

// The acceptance project of B1 and B2 (A1).
const Files AliasFiles{{"CMakeLists.txt", "project(Demo LANGUAGES CXX)\nadd_subdirectory(src)\n"},
                       {"src/CMakeLists.txt", "add_library(core STATIC)\nadd_library(Demo::core ALIAS core)\n"}};

TEST(StaticAliases, AliasOfALibraryIsADeclaredValueWithItsCall) {
    const auto aliases = aliases_of(AliasFiles, "core");

    ASSERT_EQ(aliases.size(), 1U);
    EXPECT_EQ(aliases[0].value, "Demo::core");
    EXPECT_EQ(aliases[0].visibility, Visibility::None);
    EXPECT_EQ(aliases[0].call, (DeclaringCall{.file = "src/CMakeLists.txt", .line = 2, .lock = CallLock::None}));
}

TEST(StaticAliases, AcceptanceProjectHasTheAliasAndTheProjectName) {
    const auto project = read(AliasFiles).project;

    EXPECT_EQ(project.aliases(), (model::Project::Aliases{{"Demo::core", "core"}}));
    EXPECT_EQ(project.name(), "Demo");
}

TEST(StaticAliases, AliasOfAnExecutableIsADeclaredValue) {
    const auto aliases = aliases_of({{"CMakeLists.txt", "add_executable(app main.cpp)\n"
                                                        "add_executable(Demo::app ALIAS app)\n"}},
                                    "app");

    ASSERT_EQ(aliases.size(), 1U);
    EXPECT_EQ(aliases[0].value, "Demo::app");
    EXPECT_EQ(aliases[0].call, (DeclaringCall{.file = "CMakeLists.txt", .line = 2}));
}

TEST(StaticAliases, AliasNameOrTargetWrittenWithAVariableIsLocked) {
    EXPECT_EQ(lock_of_alias({{"CMakeLists.txt", "set(NS Demo)\nadd_library(core)\nadd_library(${NS}::core ALIAS core)\n"}}),
              CallLock::Written);
    EXPECT_EQ(lock_of_alias({{"CMakeLists.txt", "set(T core)\nadd_library(core)\nadd_library(Demo::core ALIAS ${T})\n"}}),
              CallLock::Written);
    EXPECT_EQ(lock_of_alias({{"CMakeLists.txt", "add_library(core)\nadd_library(@NS@::core ALIAS core)\n"}}),
              CallLock::Written);
}

TEST(StaticAliases, AliasCallInAnIfOrAFunctionBodyIsLocked) {
    EXPECT_EQ(lock_of_alias({{"CMakeLists.txt", "add_library(core)\nif(TRUE)\n add_library(Demo::core ALIAS core)\nendif()\n"}}),
              CallLock::Block);
    EXPECT_EQ(lock_of_alias({{"CMakeLists.txt", "add_library(core)\nfunction(f)\n add_library(Demo::core ALIAS core)\n"
                                                "endfunction()\n"}}),
              CallLock::Block);
}

TEST(StaticAliases, AliasCallInAnotherFileThanTheDefinitionFileIsLocked) {
    const auto aliases = aliases_of({{"CMakeLists.txt", "add_subdirectory(core)\nadd_library(Demo::core ALIAS core)\n"},
                                     {"core/CMakeLists.txt", "add_library(core)\n"}},
                                    "core");

    ASSERT_EQ(aliases.size(), 1U);
    EXPECT_EQ(aliases[0].call, (DeclaringCall{.file = "CMakeLists.txt", .line = 2, .lock = CallLock::OtherFile}));
}

TEST(StaticProjectName, ProjectHasTheNameOfTheProjectCallOfTheTopLevelFile) {
    const auto result = read({{"CMakeLists.txt", "project(Demo LANGUAGES CXX)\nadd_subdirectory(sub)\n"},
                              {"sub/CMakeLists.txt", "project(Sub)\n"}});

    EXPECT_EQ(result.project.name(), "Demo");
}

TEST(StaticProjectName, ProjectWithoutProjectCallHasAnEmptyName) {
    EXPECT_EQ(read({{"CMakeLists.txt", "add_library(core)\n"}}).project.name(), "");
}

}  // namespace
}  // namespace agentic_cmake::loader
