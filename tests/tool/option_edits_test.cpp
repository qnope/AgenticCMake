#include <gtest/gtest.h>

#include "option_test_project.h"
#include "tool/option_edits.h"

using namespace agentic_cmake;
using namespace agentic_cmake::tool;
using namespace option_test;

namespace {

std::vector<std::string> values(const std::vector<model::SettingValue>& settings) {
    std::vector<std::string> texts;
    for (const auto& setting : settings) texts.push_back(setting.value);
    return texts;
}

std::optional<model::ChainBranch> branch_of(const std::vector<model::SettingValue>& settings,
                                            std::string_view value) {
    return std::ranges::find(settings, value, &model::SettingValue::value)->branch;
}

}  // namespace

// Create (B16)

TEST(OptionEdits, CreatingAnOptionAddsItToTheDeclaredOptionsToWrite) {
    const auto result = create_option(sample_pending(), {.name = "WITH_DOCS", .help = "Docs", .default_on = true});
    ASSERT_TRUE(result.has_value()) << result.error();
    const auto option = result->project.find_option("WITH_DOCS");
    ASSERT_TRUE(option.has_value());
    EXPECT_EQ(*option, (model::DeclaredOption{.name = "WITH_DOCS", .help = "Docs", .default_on = true, .editable = true}));
    EXPECT_EQ(result->project.options().size(), 3U);
    EXPECT_TRUE(result->changed_targets.empty());
}

TEST(OptionEdits, CreatingAnOptionIsRefusedForAnInvalidOrDeclaredName) {
    for (const auto* name : {"", "MY-OPT", "MY OPT", "1OPT", "ENABLE_SAN", "LOCKED"}) {
        EXPECT_FALSE(create_option(sample_pending(), {.name = name, .help = ""}).has_value()) << name;
    }
    EXPECT_TRUE(create_option(sample_pending(), {.name = "_Opt_2", .help = ""}).has_value());
}

// Edit (B17)

TEST(OptionEdits, EditingAnOptionChangesItsHelpAndDefaultWithoutChangingTargets) {
    const auto result =
        edit_option(sample_pending(), "ENABLE_SAN", {.name = "ENABLE_SAN", .help = "New", .default_on = true});
    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_EQ(*result->project.find_option("ENABLE_SAN"),
              (model::DeclaredOption{.name = "ENABLE_SAN", .help = "New", .default_on = true,
                                     .file = "CMakeLists.txt", .line = 5, .editable = true}));
    EXPECT_TRUE(result->changed_targets.empty());
    EXPECT_TRUE(result->changed_directories.empty());
}

TEST(OptionEdits, RenamingAnOptionRenamesItsTermInEveryCondition) {
    const auto result = edit_option(sample_pending(), "ENABLE_SAN", {.name = "USE_SAN", .help = "Sanitizers"});
    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_FALSE(result->project.find_option("ENABLE_SAN").has_value());
    EXPECT_EQ(result->project.find_option("USE_SAN")->line, 5);
    const cmake::OptionTerm renamed{.name = "USE_SAN"};
    const auto& chains = target_of(*result, "app").chains;
    EXPECT_EQ(chains[0][0]->option, renamed);
    EXPECT_EQ(chains[1][0]->option, renamed);
    EXPECT_EQ(chains[1][0]->compiler, msvc(true).compiler);
    EXPECT_EQ(chains[2][1]->option, renamed);
    EXPECT_EQ(directory_of(*result, "tests").condition->option, renamed);
    EXPECT_EQ(directory_of(*result, "docs").condition->option, (cmake::OptionTerm{.name = "USE_SAN", .negated = true}));
    EXPECT_EQ(result->changed_targets, (std::set<std::string, std::less<>>{"app"}));
    EXPECT_EQ(result->changed_directories, (std::set<std::string, std::less<>>{"docs", "tests"}));
}

TEST(OptionEdits, EditingAnOptionIsRefusedForALockedOrUnknownOption) {
    EXPECT_FALSE(edit_option(sample_pending(), "LOCKED", {.name = "LOCKED", .help = "New"}).has_value());
    EXPECT_FALSE(edit_option(sample_pending(), "MISSING", {.name = "MISSING", .help = ""}).has_value());
}

TEST(OptionEdits, RenamingAnOptionIsRefusedForAnInvalidOrUsedName) {
    for (const auto* name : {"", "BAD-NAME", "9LIVES", "LOCKED"}) {
        EXPECT_FALSE(edit_option(sample_pending(), "ENABLE_SAN", {.name = name, .help = ""}).has_value()) << name;
    }
}

// Delete (B18)

TEST(OptionEdits, DeletingAnOptionRemovesItAndItsTermFromEveryCondition) {
    const auto result = delete_option(sample_pending(), "ENABLE_SAN");
    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_FALSE(result->project.find_option("ENABLE_SAN").has_value());
    EXPECT_TRUE(result->project.find_option("LOCKED").has_value());
    const auto& app = target_of(*result, "app");
    ASSERT_EQ(app.chains.size(), 2U);
    EXPECT_EQ(app.chains[0], (cmake::ChainConditions{msvc(true)}));
    EXPECT_EQ(branch_of(app.declared.compile_options, "-fsanitize=address"), branch(0, 0));
    EXPECT_EQ(directory_of(*result, "docs").condition,
              (cmake::BlockCondition{.platform = cmake::PlatformTerm{.platforms = {cmake::Platform::Windows}}}));
    EXPECT_EQ(result->changed_targets, (std::set<std::string, std::less<>>{"app"}));
    EXPECT_EQ(result->changed_directories, (std::set<std::string, std::less<>>{"docs", "tests"}));
    EXPECT_EQ(target_of(*result, "core").chains, target_of(sample_pending(), "core").chains);
}

TEST(OptionEdits, AnIfBranchLeftWithNoTermMakesItsValuesUnconditionalAndDropsTheLaterBranches) {
    const auto result = delete_option(sample_pending(), "ENABLE_SAN");
    ASSERT_TRUE(result.has_value()) << result.error();
    const auto& app = target_of(*result, "app");
    EXPECT_EQ(values(app.declared.links), std::vector<std::string>{"asan"});
    EXPECT_EQ(app.declared.links[0].branch, std::nullopt);
    EXPECT_FALSE(std::ranges::contains(values(app.declared.compile_options), std::string{"-O2"}));
    EXPECT_EQ(values(app.declared.sources), std::vector<std::string>{"main.cpp"});
}

TEST(OptionEdits, AnElseifBranchLeftWithNoTermBecomesTheElseAndDropsTheLaterBranches) {
    const auto result = delete_option(sample_pending(), "ENABLE_SAN");
    ASSERT_TRUE(result.has_value()) << result.error();
    const auto& app = target_of(*result, "app");
    EXPECT_EQ(app.chains[1], (cmake::ChainConditions{msvc(), std::nullopt}));
    EXPECT_EQ(branch_of(app.declared.compile_options, "/W4"), branch(1, 0));
    EXPECT_EQ(branch_of(app.declared.compile_options, "-Wall"), branch(1, 1));
    EXPECT_FALSE(std::ranges::contains(values(app.declared.compile_options), std::string{"-Wextra"}));
}

TEST(OptionEdits, ADirectoryConditionLeftWithNoTermBecomesNoCondition) {
    const auto result = delete_option(sample_pending(), "ENABLE_SAN");
    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_EQ(directory_of(*result, "tests").condition, std::nullopt);
    EXPECT_EQ(directory_of(*result, "src").condition, std::nullopt);
}

TEST(OptionEdits, DeletingAnOptionIsRefusedForALockedOrUnknownOption) {
    EXPECT_FALSE(delete_option(sample_pending(), "LOCKED").has_value());
    EXPECT_FALSE(delete_option(sample_pending(), "MISSING").has_value());
}

// Acceptance A1: deleting ENABLE_SAN used by `if(ENABLE_SAN AND NOT MSVC)` leaves the chain `if(NOT MSVC)`.
TEST(OptionEdits, DeletingTheSanitizerOptionLeavesTheChainIfNotMsvc) {
    auto pending = sample_pending();
    auto app = target_of(pending, "app");
    app.chains = {{san_and_not_msvc()}};
    app.declared.links.clear();
    app.declared.compile_options = {value_in("-fsanitize=address", branch(0, 0))};
    pending.project = pending.project.with_targets(pending.project.directories(), {app});
    const auto result = delete_option(pending, "ENABLE_SAN");
    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_EQ(target_of(*result, "app").chains, std::vector<cmake::ChainConditions>{{msvc(true)}});
    EXPECT_EQ(target_of(*result, "app").declared.compile_options[0].branch, branch(0, 0));
}
