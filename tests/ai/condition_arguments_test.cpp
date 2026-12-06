#include <gtest/gtest.h>

#include <nlohmann/json.hpp>

#include "ai/condition_arguments.h"
#include "cmake/block_condition.h"

using namespace agentic_cmake;
using nlohmann::json;

namespace {

cmake::BlockCondition option_and_not_windows_or_linux() {
    using enum cmake::Platform;
    return cmake::BlockCondition{
        .option = cmake::OptionTerm{.name = "USE_X", .negated = false},
        .compiler = std::nullopt,
        .platform = cmake::PlatformTerm{.platforms = {Windows, Linux}, .negated = true},
    };
}

}  // namespace

TEST(ConditionArgumentsTest, AConditionHasItsOptionAndItsNegatedPlatforms) {
    const auto condition = ai::read_block_condition(
        json::parse(R"({"option":{"name":"USE_X"},"platform":{"platforms":["windows","linux"],"negated":true}})"));

    EXPECT_EQ(condition, option_and_not_windows_or_linux());
}

TEST(ConditionArgumentsTest, ACompilerTermHasItsCompilersNotNegated) {
    using enum cmake::Compiler;
    const auto condition = ai::read_block_condition(json::parse(R"({"compiler":{"compilers":["msvc","apple_clang"]}})"));

    EXPECT_EQ(condition, (cmake::BlockCondition{
                             .option = std::nullopt,
                             .compiler = cmake::CompilerTerm{.compilers = {Msvc, AppleClang}, .negated = false},
                             .platform = std::nullopt,
                         }));
}

TEST(ConditionArgumentsTest, AConfigurationTermHasItsConfigurationsNotNegated) {
    using enum cmake::Configuration;
    const auto term = ai::read_configuration_term(json::parse(R"({"configurations":["debug","rel_with_deb_info"]})"));

    EXPECT_EQ(term, (cmake::ConfigurationTerm{.configurations = {Debug, RelWithDebInfo}, .negated = false}));
}

TEST(ConditionArgumentsTest, AnUnknownPlatformCompilerOrConfigurationIsRefused) {
    EXPECT_EQ(ai::read_block_condition(json::parse(R"({"platform":{"platforms":["windows","bsd"]}})")),
              std::unexpected("Argument platforms must be one of: windows, apple, linux"));
    EXPECT_EQ(ai::read_block_condition(json::parse(R"({"compiler":{"compilers":["borland"]}})")),
              std::unexpected("Argument compilers must be one of: msvc, gnu, clang, apple_clang, intel_llvm"));
    EXPECT_EQ(ai::read_configuration_term(json::parse(R"({"configurations":["profile"]})")),
              std::unexpected("Argument configurations must be one of: debug, release, rel_with_deb_info, min_size_rel"));
}

TEST(ConditionArgumentsTest, ATermOfTheWrongJsonTypeIsRefused) {
    EXPECT_EQ(ai::read_block_condition(json::parse(R"({"platform":"windows"})")),
              std::unexpected("Argument platform must be an object"));
    EXPECT_EQ(ai::read_block_condition(json::parse(R"({"option":{"name":"USE_X","negated":"yes"}})")),
              std::unexpected("Argument negated must be a boolean"));
    EXPECT_EQ(ai::read_block_condition(json::parse(R"({"compiler":{"compilers":"msvc"}})")),
              std::unexpected("Argument compilers must be an array of strings"));
    EXPECT_EQ(ai::read_block_condition(json::parse(R"({"option":{}})")), std::unexpected("Missing argument name"));
    EXPECT_EQ(ai::read_configuration_term(json::parse(R"("debug")")),
              std::unexpected("Argument configuration must be an object"));
}

TEST(ConditionArgumentsTest, AConditionArgumentIsOptionalAndMustBeAnObject) {
    using enum cmake::Configuration;
    EXPECT_EQ(ai::optional_condition_argument(json::object(), "condition"), std::nullopt);
    EXPECT_EQ(ai::optional_condition_argument(json{{"condition", 1}}, "condition"),
              std::unexpected("Argument condition must be an object"));
    EXPECT_EQ(ai::optional_configuration_argument(json{{"configuration", {{"configurations", {"release"}}}}},
                                                  "configuration"),
              (cmake::ConfigurationTerm{.configurations = {Release}, .negated = false}));
}

TEST(ConditionArgumentsTest, AConditionIsWrittenWithNegatedAlwaysAndNoAbsentTerm) {
    const auto written = ai::block_condition_json(option_and_not_windows_or_linux());

    EXPECT_EQ(written, json::parse(R"({"option":{"name":"USE_X","negated":false},
                                      "platform":{"platforms":["windows","linux"],"negated":true}})"));
    EXPECT_EQ(ai::read_block_condition(written), option_and_not_windows_or_linux());
}

TEST(ConditionArgumentsTest, ACompilerTermIsWrittenAndReadBack) {
    using enum cmake::Compiler;
    const cmake::BlockCondition condition{
        .option = std::nullopt,
        .compiler = cmake::CompilerTerm{.compilers = {Gnu, IntelLlvm}, .negated = true},
        .platform = std::nullopt,
    };
    const auto written = ai::block_condition_json(condition);

    EXPECT_EQ(written, json::parse(R"({"compiler":{"compilers":["gnu","intel_llvm"],"negated":true}})"));
    EXPECT_EQ(ai::read_block_condition(written), condition);
}

TEST(ConditionArgumentsTest, AConfigurationTermIsWrittenWithNegatedAlwaysAndReadBack) {
    using enum cmake::Configuration;
    const cmake::ConfigurationTerm term{.configurations = {Release, MinSizeRel}, .negated = false};
    const auto written = ai::configuration_term_json(term);

    EXPECT_EQ(written, json::parse(R"({"configurations":["release","min_size_rel"],"negated":false})"));
    EXPECT_EQ(ai::read_configuration_term(written), term);
}

TEST(ConditionArgumentsTest, TheSchemasDescribeTheTermsAndTheirValues) {
    const auto condition = ai::block_condition_schema();
    const auto configuration = ai::configuration_term_schema();

    EXPECT_EQ(condition["type"], "object");
    EXPECT_EQ(condition["properties"]["platform"]["properties"]["platforms"]["items"]["enum"],
              json::parse(R"(["windows","apple","linux"])"));
    EXPECT_EQ(condition["properties"]["option"]["required"], json::parse(R"(["name"])"));
    EXPECT_EQ(configuration["properties"]["configurations"]["items"]["enum"],
              json::parse(R"(["debug","release","rel_with_deb_info","min_size_rel"])"));
}
