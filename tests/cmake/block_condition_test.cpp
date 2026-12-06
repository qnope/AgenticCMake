#include <gtest/gtest.h>

#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "cmake/block_condition.h"
#include "cmake/command_parser.h"

namespace {

using agentic_cmake::cmake::block_condition_text;
using agentic_cmake::cmake::BlockCondition;
using agentic_cmake::cmake::Compiler;
using agentic_cmake::cmake::CompilerTerm;
using agentic_cmake::cmake::condition_column_text;
using agentic_cmake::cmake::Configuration;
using agentic_cmake::cmake::ConfigurationTerm;
using agentic_cmake::cmake::ConfiguredValue;
using agentic_cmake::cmake::configured_value_text;
using agentic_cmake::cmake::OptionNames;
using agentic_cmake::cmake::OptionTerm;
using agentic_cmake::cmake::parse_block_condition;
using agentic_cmake::cmake::parse_commands;
using agentic_cmake::cmake::Platform;
using agentic_cmake::cmake::PlatformTerm;
using agentic_cmake::cmake::read_configured_value;

const OptionNames Declared{"ENABLE_SANITIZERS", "ENABLE_TESTS"};

// The condition read from `if(<arguments>)`, as the parser gives its arguments.
std::optional<BlockCondition> parse(const std::string& arguments,
                                    const OptionNames& declared = Declared) {
    const auto calls = parse_commands("if(" + arguments + ")\n");
    return parse_block_condition(calls.at(0).arguments, declared);
}

BlockCondition option(const std::string& name, bool negated = false) {
    return {.option = OptionTerm{.name = name, .negated = negated}};
}

BlockCondition compilers(std::set<Compiler> ids, bool negated = false) {
    return {.compiler = CompilerTerm{.compilers = std::move(ids), .negated = negated}};
}

BlockCondition platforms(std::set<Platform> ids, bool negated = false) {
    return {.platform = PlatformTerm{.platforms = std::move(ids), .negated = negated}};
}

const BlockCondition SanitizersNotMsvc{
    .option = OptionTerm{.name = "ENABLE_SANITIZERS"},
    .compiler = CompilerTerm{.compilers = {Compiler::Msvc}, .negated = true}};

struct WrittenCondition {
    BlockCondition condition;
    std::string text;
};

const std::vector<WrittenCondition> Written{
    {option("ENABLE_TESTS"), "ENABLE_TESTS"},
    {compilers({Compiler::Msvc}), "MSVC"},
    {compilers({Compiler::Gnu}), R"(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")"},
    {compilers({Compiler::Clang}), R"(CMAKE_CXX_COMPILER_ID STREQUAL "Clang")"},
    {compilers({Compiler::AppleClang}), R"(CMAKE_CXX_COMPILER_ID STREQUAL "AppleClang")"},
    {compilers({Compiler::IntelLlvm}), R"(CMAKE_CXX_COMPILER_ID STREQUAL "IntelLLVM")"},
    {platforms({Platform::Windows}), "WIN32"},
    {platforms({Platform::Apple}), "APPLE"},
    {platforms({Platform::Linux}), "LINUX"},
    {compilers({Compiler::Msvc, Compiler::Clang}),
     R"((MSVC OR CMAKE_CXX_COMPILER_ID STREQUAL "Clang"))"},
    {platforms({Platform::Windows, Platform::Apple}), "(WIN32 OR APPLE)"},
    {option("ENABLE_TESTS", true), "NOT ENABLE_TESTS"},
    {platforms({Platform::Linux}, true), "NOT LINUX"},
    {SanitizersNotMsvc, "ENABLE_SANITIZERS AND NOT MSVC"},
    {{.option = OptionTerm{.name = "ENABLE_TESTS"},
      .compiler = CompilerTerm{.compilers = {Compiler::Gnu, Compiler::Clang}},
      .platform = PlatformTerm{.platforms = {Platform::Linux}, .negated = true}},
     R"(ENABLE_TESTS AND (CMAKE_CXX_COMPILER_ID STREQUAL "GNU" OR )"
     R"(CMAKE_CXX_COMPILER_ID STREQUAL "Clang") AND NOT LINUX)"},
};

ConfigurationTerm configurations(std::set<Configuration> names, bool negated = false) {
    return {.configurations = std::move(names), .negated = negated};
}

using Chain = std::vector<std::optional<BlockCondition>>;

}  // namespace

TEST(BlockCondition, EachConditionIsWrittenAsItsIfArguments) {
    for (const auto& [condition, text] : Written) {
        EXPECT_EQ(block_condition_text(condition), text);
    }
}

TEST(BlockCondition, EachWrittenTextParsesBackToItsCondition) {
    for (const auto& [condition, text] : Written) {
        EXPECT_EQ(parse(text), condition) << text;
    }
}

TEST(BlockCondition, TermsAndAlternativesParseInAnyOrder) {
    EXPECT_EQ(parse("NOT MSVC AND ENABLE_SANITIZERS"), SanitizersNotMsvc);
    EXPECT_EQ(parse(R"((CMAKE_CXX_COMPILER_ID STREQUAL "Clang" OR MSVC))"),
              compilers({Compiler::Msvc, Compiler::Clang}));
    EXPECT_EQ(parse("(APPLE OR WIN32)"), platforms({Platform::Windows, Platform::Apple}));
    EXPECT_EQ(parse("LINUX AND MSVC"), (BlockCondition{
                                           .compiler = CompilerTerm{.compilers = {Compiler::Msvc}},
                                           .platform = PlatformTerm{.platforms = {Platform::Linux}}}));
}

TEST(BlockCondition, UnquotedCompilerIdParses) {
    EXPECT_EQ(parse("CMAKE_CXX_COMPILER_ID STREQUAL GNU"), compilers({Compiler::Gnu}));
}

TEST(BlockCondition, OtherArgumentListsGiveNoCondition) {
    for (const char* arguments : {
             "UNDECLARED",
             "ENABLE_TESTS OR MSVC",
             "CMAKE_VERSION VERSION_LESS 3.20",
             "",
             "NOT",
             "MSVC AND",
             "AND MSVC",
             "(MSVC OR WIN32)",
             "(MSVC OR APPLE",
             "MSVC AND WIN32 AND MSVC",
             "ENABLE_TESTS AND ENABLE_SANITIZERS",
             R"(CMAKE_CXX_COMPILER_ID STREQUAL "Unknown")",
             R"(CMAKE_CXX_COMPILER_ID STREQUAL)",
             R"("ENABLE_TESTS")",
             "NOT NOT MSVC",
         }) {
        EXPECT_EQ(parse(arguments), std::nullopt) << "if(" << arguments << ")";
    }
}

TEST(BlockCondition, ABareNameIsAnOptionOnlyWhenDeclared) {
    EXPECT_EQ(parse("ENABLE_TESTS", {}), std::nullopt);
    EXPECT_EQ(parse("ENABLE_TESTS", {"ENABLE_TESTS"}), option("ENABLE_TESTS"));
}

TEST(BlockCondition, ConfigurationTermIsWrittenAsAGeneratorExpression) {
    EXPECT_EQ(configured_value_text({.value = "-O0", .configuration = configurations({Configuration::Debug})}),
              "$<$<CONFIG:Debug>:-O0>");
    EXPECT_EQ(configured_value_text(
                  {.value = "v",
                   .configuration = configurations({Configuration::Debug, Configuration::RelWithDebInfo})}),
              "$<$<CONFIG:Debug,RelWithDebInfo>:v>");
    EXPECT_EQ(configured_value_text(
                  {.value = "v", .configuration = configurations({Configuration::Debug}, true)}),
              "$<$<NOT:$<CONFIG:Debug>>:v>");
    EXPECT_EQ(configured_value_text({.value = "plain"}), "plain");
}

TEST(BlockCondition, ConfigurationGeneratorExpressionIsReadBack) {
    EXPECT_EQ(read_configured_value("$<$<CONFIG:Debug,RelWithDebInfo>:v>"),
              (ConfiguredValue{.value = "v",
                               .configuration = configurations(
                                   {Configuration::Debug, Configuration::RelWithDebInfo})}));
    EXPECT_EQ(read_configured_value("$<$<NOT:$<CONFIG:Debug>>:v>"),
              (ConfiguredValue{.value = "v",
                               .configuration = configurations({Configuration::Debug}, true)}));
    EXPECT_EQ(read_configured_value("$<$<CONFIG:Release,MinSizeRel>:-O2>"),
              (ConfiguredValue{.value = "-O2",
                               .configuration = configurations(
                                   {Configuration::Release, Configuration::MinSizeRel})}));
}

TEST(BlockCondition, OtherTextIsReadAsAPlainValue) {
    for (const char* text : {"$<BOOL:x>", "plain", "$<$<CONFIG:Debug>:v>x",
                             "$<$<CONFIG:Other>:v>", "$<$<CONFIG:>:v>", "$<$<CONFIG:Debug>:v",
                             "$<$<NOT:$<CONFIG:Debug>>:v>>"}) {
        EXPECT_EQ(read_configured_value(text), (ConfiguredValue{.value = text})) << text;
    }
}

TEST(BlockCondition, ColumnOfTheIfBranchShowsItsCondition) {
    const Chain chain{SanitizersNotMsvc, std::nullopt};
    EXPECT_EQ(condition_column_text(chain, 0, std::nullopt), "ENABLE_SANITIZERS AND NOT MSVC");
}

TEST(BlockCondition, ColumnOfAnElseifNegatesThePreviousBranches) {
    const Chain chain{option("A"), option("B")};
    EXPECT_EQ(condition_column_text(chain, 1, std::nullopt), "NOT A AND B");
}

TEST(BlockCondition, ColumnOfAnElseNegatesEveryPreviousBranch) {
    const Chain chain{compilers({Compiler::Msvc}), platforms({Platform::Apple}), std::nullopt};
    EXPECT_EQ(condition_column_text(chain, 2, std::nullopt), "NOT MSVC AND NOT APPLE");
    EXPECT_EQ(condition_column_text(Chain{compilers({Compiler::Msvc}), std::nullopt}, 1, std::nullopt),
              "NOT MSVC");
}

TEST(BlockCondition, ColumnNegationOfANegatedTermRemovesItsNot) {
    const Chain chain{compilers({Compiler::Msvc}, true), std::nullopt};
    EXPECT_EQ(condition_column_text(chain, 1, std::nullopt), "MSVC");
}

TEST(BlockCondition, ColumnNegationOfSeveralTermsIsParenthesized) {
    const Chain chain{SanitizersNotMsvc, std::nullopt};
    EXPECT_EQ(condition_column_text(chain, 1, std::nullopt),
              "NOT (ENABLE_SANITIZERS AND NOT MSVC)");
}

TEST(BlockCondition, ColumnAddsTheConfigurationTerm) {
    const Chain chain{compilers({Compiler::Msvc})};
    EXPECT_EQ(condition_column_text(chain, 0, configurations({Configuration::Debug})),
              "MSVC AND $<CONFIG:Debug>");
    EXPECT_EQ(condition_column_text(chain, 0, configurations({Configuration::Debug}, true)),
              "MSVC AND $<NOT:$<CONFIG:Debug>>");
}

TEST(BlockCondition, ColumnShowsTheConfigurationTermAloneWithoutBranch) {
    EXPECT_EQ(condition_column_text({}, std::nullopt,
                                    configurations({Configuration::Debug, Configuration::Release})),
              "$<CONFIG:Debug,Release>");
}

TEST(BlockCondition, ColumnOfAValueWithNoConditionIsEmpty) {
    EXPECT_EQ(condition_column_text({}, std::nullopt, std::nullopt), "");
}
