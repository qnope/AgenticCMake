#include <algorithm>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "cmake/block_condition.h"
#include "loader/declared_settings.h"
#include "loader/static_reader.h"
#include "model/project.h"
#include "model/target_settings.h"
#include "static_reader_test_helpers.h"

namespace agentic_cmake::loader {
namespace {

using cmake::BlockCondition;
using cmake::ChainConditions;
using cmake::Compiler;
using cmake::CompilerTerm;
using cmake::Configuration;
using cmake::ConfigurationTerm;
using cmake::OptionTerm;
using model::CallLock;
using model::ChainBranch;
using model::ChainLines;
using model::SettingValue;
using Values = std::vector<SettingValue>;
using namespace static_reader_test;

const BlockCondition Msvc{.compiler = CompilerTerm{.compilers = {Compiler::Msvc}}};

// The value `value` among `values`; a default value when none holds it.
SettingValue value_of(const Values& values, const std::string& value) {
    const auto found = std::ranges::find(values, value, &SettingValue::value);
    EXPECT_NE(found, values.end()) << value;
    return found == values.end() ? SettingValue{} : *found;
}

// The target `app` of a project whose only file is `text`.
model::Target app_of(const std::string& text) {
    return target(read({{"CMakeLists.txt", text}}).project, "app");
}

TEST(StaticConditions, AcceptanceChainAndConfigurationValuesAreReadUnlocked) {
    const auto app = app_of("add_executable(app)\n"
                            "if(MSVC)\n"
                            "  target_compile_options(app PRIVATE /W4)\n"
                            "else()\n"
                            "  target_compile_options(app PRIVATE -Wall)\n"
                            "endif()\n"
                            "target_compile_options(app PRIVATE $<$<CONFIG:Debug>:-O0>)\n");
    const auto& options = app.declared.compile_options;

    EXPECT_EQ(app.chains, (std::vector<ChainConditions>{{Msvc, std::nullopt}}));
    EXPECT_EQ(value_of(options, "/W4").branch, (ChainBranch{.chain = 0, .branch = 0}));
    EXPECT_EQ(value_of(options, "-Wall").branch, (ChainBranch{.chain = 0, .branch = 1}));
    EXPECT_EQ(value_of(options, "-O0").branch, std::nullopt);
    EXPECT_EQ(value_of(options, "-O0").configuration, (ConfigurationTerm{.configurations = {Configuration::Debug}}));
    for (const auto* value : {"/W4", "-Wall", "-O0"}) {
        EXPECT_EQ(value_of(options, value).call.lock, CallLock::None) << value;
    }
}

TEST(StaticConditions, RecognizedChainRecordsTheFileAndLinesOfItsIfToItsEndif) {
    const auto app = target(read({{"CMakeLists.txt", "add_subdirectory(app)\n"},
                                  {"app/CMakeLists.txt",
                                   "add_executable(app)\n"
                                   "\n"
                                   "if(MSVC)\n"
                                   "  target_compile_options(app PRIVATE /W4)\n"
                                   "endif(\n"
                                   ")\n"}})
                                .project,
                            "app");

    EXPECT_EQ(app.chain_lines,
              (std::vector<ChainLines>{{.file = "app/CMakeLists.txt",
                                        .first_line = 3,
                                        .last_line = 6,
                                        .bodies = {{.first_line = 4, .last_line = 4}}}}));
}

TEST(StaticConditions, RecognizedChainRecordsTheBodyLinesOfEachBranchAfterItsHead) {
    const auto app = app_of("add_executable(app)\n"
                            "if((MSVC OR\n"
                            "   CMAKE_CXX_COMPILER_ID STREQUAL \"GNU\"))\n"
                            "  # a comment\n"
                            "  target_compile_definitions(app PRIVATE ${W})\n"
                            "elseif(WIN32)\n"
                            "else()\n"
                            "  target_compile_definitions(app PRIVATE O)\n"
                            "\n"
                            "endif()\n");

    ASSERT_EQ(app.chain_lines.size(), 1U);
    EXPECT_EQ(app.chain_lines[0].bodies, (std::vector<model::BodyLines>{{.first_line = 4, .last_line = 5},
                                                                        {.first_line = 7, .last_line = 6},
                                                                        {.first_line = 8, .last_line = 9}}));
}

TEST(StaticConditions, EachChainIsRecordedInTheOrderOfItsAppearance) {
    const auto app = app_of("option(WITH_X \"\" ON)\n"
                            "add_executable(app)\n"
                            "if(WITH_X)\n"
                            "  target_link_libraries(app PRIVATE x)\n"
                            "endif()\n"
                            "if(MSVC)\n"
                            "  # a comment\n"
                            "  target_compile_definitions(app PRIVATE W)\n"
                            "endif()\n");

    EXPECT_EQ(app.chains, (std::vector<ChainConditions>{{BlockCondition{.option = OptionTerm{.name = "WITH_X"}}},
                                                        {Msvc}}));
    EXPECT_EQ(value_of(app.declared.links, "x").branch, (ChainBranch{.chain = 0, .branch = 0}));
    EXPECT_EQ(value_of(app.declared.compile_definitions, "W").branch, (ChainBranch{.chain = 1, .branch = 0}));
    EXPECT_EQ(app.chain_lines.size(), 2U);
}

TEST(StaticConditions, ValuesOfABranchDecidedFalseAreReadToo) {
    const auto app = app_of("option(WITH_X \"\" OFF)\n"
                            "add_executable(app)\n"
                            "if(WITH_X)\n"
                            "  target_link_libraries(app PRIVATE x)\n"
                            "elseif(MSVC)\n"
                            "  target_link_libraries(app PRIVATE m)\n"
                            "else()\n"
                            "  target_link_libraries(app PRIVATE other)\n"
                            "endif()\n");
    const auto& links = app.declared.links;

    EXPECT_EQ(app.chains.size(), 1U);
    EXPECT_EQ(value_of(links, "x").branch, (ChainBranch{.chain = 0, .branch = 0}));
    EXPECT_EQ(value_of(links, "m").branch, (ChainBranch{.chain = 0, .branch = 1}));
    EXPECT_EQ(value_of(links, "other").branch, (ChainBranch{.chain = 0, .branch = 2}));
    EXPECT_EQ(value_of(links, "x").call.lock, CallLock::None);
}

TEST(StaticConditions, VariableOrFileSetInARecognizedBranchKeepsItsLock) {
    const auto app = app_of("add_executable(app)\n"
                            "if(MSVC)\n"
                            "  target_compile_definitions(app PRIVATE ${DEFS})\n"
                            "  target_sources(app PRIVATE FILE_SET HEADERS FILES a.h)\n"
                            "  target_compile_definitions(app PRIVATE W)\n"
                            "endif()\n");

    EXPECT_EQ(value_of(app.declared.compile_definitions, "${DEFS}").call.lock, CallLock::Written);
    EXPECT_EQ(value_of(app.declared.sources, "a.h").call.lock, CallLock::Written);
    EXPECT_EQ(value_of(app.declared.compile_definitions, "W").call.lock, CallLock::None);
    EXPECT_EQ(value_of(app.declared.sources, "a.h").branch, (ChainBranch{.chain = 0, .branch = 0}));
}

// Expects that the value `W` of app keeps the lock Block, out of any chain, when `chain` follows the
// definitions of app and lib.
void expect_block_lock(const std::string& chain) {
    const auto app = app_of("add_executable(app)\nadd_library(lib)\n" + chain);
    EXPECT_EQ(value_of(app.declared.compile_definitions, "W").call.lock, CallLock::Block) << chain;
    EXPECT_EQ(value_of(app.declared.compile_definitions, "W").branch, std::nullopt) << chain;
    EXPECT_TRUE(app.chains.empty()) << chain;
}

TEST(StaticConditions, UnrecognizedConditionKeepsTheBlockLock) {
    expect_block_lock("if(CMAKE_SYSTEM_NAME STREQUAL \"Windows\")\n"
                      "  target_compile_definitions(app PRIVATE W)\n"
                      "endif()\n");
    expect_block_lock("if(MSVC)\n"
                      "  target_compile_definitions(app PRIVATE X)\n"
                      "elseif(UNDECLARED)\n"
                      "  target_compile_definitions(app PRIVATE W)\n"
                      "endif()\n");
}

TEST(StaticConditions, CallOfAnotherTargetOrAnotherCommandKeepsTheBlockLock) {
    expect_block_lock("if(MSVC)\n"
                      "  target_compile_definitions(app PRIVATE W)\n"
                      "  target_compile_definitions(lib PRIVATE L)\n"
                      "endif()\n");
    expect_block_lock("if(MSVC)\n"
                      "  target_compile_definitions(app PRIVATE W)\n"
                      "  message(STATUS hello)\n"
                      "endif()\n");
}

TEST(StaticConditions, ChainNestedInAnotherBlockKeepsTheBlockLock) {
    expect_block_lock("if(WIN32)\n"
                      "  if(MSVC)\n"
                      "    target_compile_definitions(app PRIVATE W)\n"
                      "  endif()\n"
                      "endif()\n");
    expect_block_lock("foreach(item a b)\n"
                      "  if(MSVC)\n"
                      "    target_compile_definitions(app PRIVATE W)\n"
                      "  endif()\n"
                      "endforeach()\n");
}

TEST(StaticConditions, ChainOutsideTheDefinitionFileKeepsItsLock) {
    const auto app = target(read({{"CMakeLists.txt", "add_executable(app)\ninclude(cmake/more.cmake)\n"},
                                  {"cmake/more.cmake",
                                   "if(MSVC)\n"
                                   "  target_compile_definitions(app PRIVATE W)\n"
                                   "endif()\n"}})
                                .project,
                            "app");

    EXPECT_NE(value_of(app.declared.compile_definitions, "W").call.lock, CallLock::None);
    EXPECT_TRUE(app.chains.empty());
}

TEST(StaticConditions, ConfigurationGeneratorExpressionIsReadAsTheValueWithItsTerm) {
    const auto app = app_of("add_executable(app)\n"
                            "target_compile_definitions(app PRIVATE $<$<NOT:$<CONFIG:Release,MinSizeRel>>:CHECKS> "
                            "PLAIN)\n");
    const auto checks = value_of(app.declared.compile_definitions, "CHECKS");

    EXPECT_EQ(checks.configuration,
              (ConfigurationTerm{.configurations = {Configuration::Release, Configuration::MinSizeRel},
                                 .negated = true}));
    EXPECT_EQ(checks.call.lock, CallLock::None);
    EXPECT_EQ(value_of(app.declared.compile_definitions, "PLAIN").configuration, std::nullopt);
}

TEST(StaticConditions, OtherGeneratorExpressionStillLocksItsCall) {
    const auto app = app_of("add_executable(app)\n"
                            "target_compile_definitions(app PRIVATE $<BOOL:x> $<$<CONFIG:Debug>:D>)\n"
                            "target_compile_options(app PRIVATE $<$<CONFIG:Debug>:$<TARGET_FILE:app>>)\n");

    EXPECT_EQ(value_of(app.declared.compile_definitions, "$<BOOL:x>").call.lock, CallLock::Written);
    EXPECT_EQ(value_of(app.declared.compile_definitions, "$<$<CONFIG:Debug>:D>").call.lock, CallLock::Written);
    EXPECT_EQ(value_of(app.declared.compile_options, "$<$<CONFIG:Debug>:$<TARGET_FILE:app>>").call.lock,
              CallLock::Written);
}

TEST(StaticConditions, LoadedProjectTakesTheChainLinesOfTheStaticProject) {
    const std::vector<ChainLines> lines{{.file = "CMakeLists.txt", .first_line = 2, .last_line = 4}};
    const model::Project loaded{{model::Directory{.source_path = "."}}, {model::Target{.name = "app"}}};
    const model::Project read_project{{model::Directory{.source_path = "."}},
                                      {model::Target{.name = "app", .chains = {{Msvc}}, .chain_lines = lines}}};

    const auto merged = with_declared_settings(loaded, read_project).find_target("app");

    ASSERT_TRUE(merged.has_value());
    EXPECT_EQ(merged->chain_lines, lines);
}

}  // namespace
}  // namespace agentic_cmake::loader
