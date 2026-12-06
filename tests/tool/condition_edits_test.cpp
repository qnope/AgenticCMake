#include <gtest/gtest.h>

#include <QString>
#include <QtLogging>

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

#include "tool/condition_edits.h"

using namespace agentic_cmake::model;
using namespace agentic_cmake::tool;
using agentic_cmake::cmake::BlockCondition;
using agentic_cmake::cmake::ChainConditions;
using agentic_cmake::cmake::Compiler;
using agentic_cmake::cmake::CompilerTerm;
using agentic_cmake::cmake::Configuration;
using agentic_cmake::cmake::ConfigurationTerm;
using agentic_cmake::cmake::OptionTerm;
using agentic_cmake::cmake::Platform;
using agentic_cmake::cmake::PlatformTerm;

namespace {

SettingValue unlocked(std::string value) {
    return {.value = std::move(value), .visibility = Visibility::Private, .call = {.file = "app/CMakeLists.txt"}};
}

BlockCondition msvc() { return {.compiler = CompilerTerm{.compilers = {Compiler::Msvc}}}; }
BlockCondition gnu() { return {.compiler = CompilerTerm{.compilers = {Compiler::Gnu}}}; }
BlockCondition clang() { return {.compiler = CompilerTerm{.compilers = {Compiler::Clang}}}; }
BlockCondition option(std::string name) { return {.option = OptionTerm{.name = std::move(name)}}; }

// `app` has five unlocked compile options and a locked one; `zlib` is external, with one unlocked compile
// option; the option ENABLE_TESTS is declared; the directory `tests` has an editable condition, `locked` has
// not, `external` is external.
PendingProject sample_pending() {
    Target app{.name = "app", .type = TargetType::Executable, .directory = 1, .editable = true};
    app.declared.compile_options = {unlocked("/W4"), unlocked("/WX"), unlocked("-Wall"), unlocked("-Wextra"),
                                    unlocked("-O0")};
    app.declared.compile_options.push_back(
        {.value = "${FLAGS}", .call = {.file = "app/CMakeLists.txt", .lock = CallLock::Written}});
    Target zlib{.name = "zlib", .type = TargetType::StaticLibrary, .external = true};
    zlib.declared.compile_options = {unlocked("-O2")};
    return PendingProject{
        .project = Project{{Directory{.source_path = ".", .subdirectories = {1, 2, 3, 4}, .condition_editable = true},
                            Directory{.source_path = "app", .parent = 0, .targets = {"app"}, .condition_editable = true},
                            Directory{.source_path = "tests", .parent = 0, .condition_editable = true},
                            Directory{.source_path = "locked", .parent = 0},
                            Directory{.source_path = "external", .parent = 0, .external = true,
                                      .condition_editable = true}},
                           {app, zlib},
                           {},
                           {},
                           {},
                           {DeclaredOption{.name = "ENABLE_TESTS", .file = "CMakeLists.txt", .editable = true}}},
    };
}

Target target_of(const PendingProject& pending, std::string_view name) { return *pending.project.find_target(name); }

const SettingValue& option_value(const Target& target, std::size_t index) {
    return target.declared.compile_options.at(index);
}

PendingProject set(const PendingProject& pending, std::size_t index, const ConditionRequest& request) {
    auto result = set_condition(pending, "app", SettingCategory::CompileOptions, index, request);
    EXPECT_TRUE(result.has_value()) << result.error();
    return result ? *result : pending;
}

// `app` with one chain `if(MSVC)` holding /W4, `elseif(GNU)` holding -Wall and `else()` holding -Wextra.
PendingProject with_full_chain() {
    auto pending = set(sample_pending(), 0, {.block = NewBlock{msvc()}});
    pending = set(pending, 3, {.block = ChainBranchRequest{.chain = 0}});
    return set(pending, 2, {.block = ChainBranchRequest{.chain = 0, .condition = gnu()}});
}

void expect_refused(const PendingProject& pending, std::size_t index, const ConditionRequest& request) {
    const auto result = set_condition(pending, "app", SettingCategory::CompileOptions, index, request);
    EXPECT_FALSE(result.has_value());
}

}  // namespace

TEST(ConditionEdits, NoBlockMakesTheValueUnconditionalWithItsConfigurationTerm) {
    const ConfigurationTerm debug{.configurations = {Configuration::Debug}};
    auto pending = set(sample_pending(), 0, {.block = NewBlock{msvc()}});
    pending = set(pending, 0, {.block = NoBlock{}, .configuration = debug});
    const auto app = target_of(pending, "app");
    EXPECT_EQ(option_value(app, 0).branch, std::nullopt);
    EXPECT_EQ(option_value(app, 0).configuration, debug);
    EXPECT_EQ(option_value(app, 0).value, "/W4");
    EXPECT_TRUE(pending.changed_targets.contains("app"));
}

TEST(ConditionEdits, AConfigurationTermIsSetOnAValueInABlock) {
    const ConfigurationTerm not_release{.configurations = {Configuration::Release}, .negated = true};
    const auto pending = set(sample_pending(), 4, {.block = NewBlock{gnu()}, .configuration = not_release});
    const auto app = target_of(pending, "app");
    EXPECT_EQ(option_value(app, 4).branch, (ChainBranch{.chain = 0, .branch = 0}));
    EXPECT_EQ(option_value(app, 4).configuration, not_release);
}

TEST(ConditionEdits, ANewBlockWithTheConditionOfAOneBranchChainJoinsIt) {
    auto pending = set(sample_pending(), 0, {.block = NewBlock{msvc()}});
    pending = set(pending, 1, {.block = NewBlock{msvc()}});
    pending = set(pending, 2, {.block = ChainBranchRequest{.chain = 0}});
    const auto app = target_of(pending, "app");
    EXPECT_EQ(app.chains, (std::vector<ChainConditions>{{msvc(), std::nullopt}}));
    EXPECT_EQ(option_value(app, 0).branch, (ChainBranch{.chain = 0, .branch = 0}));
    EXPECT_EQ(option_value(app, 1).branch, (ChainBranch{.chain = 0, .branch = 0}));
    EXPECT_EQ(option_value(app, 2).branch, (ChainBranch{.chain = 0, .branch = 1}));
    EXPECT_EQ(option_value(app, 3).branch, std::nullopt);
    EXPECT_TRUE(pending.changed_targets.contains("app"));
}

TEST(ConditionEdits, ANewBlockWithAnotherConditionAddsAChainAtTheEnd) {
    auto pending = set(sample_pending(), 0, {.block = NewBlock{msvc()}});
    pending = set(pending, 2, {.block = NewBlock{gnu()}});
    const auto app = target_of(pending, "app");
    EXPECT_EQ(app.chains, (std::vector<ChainConditions>{{msvc()}, {gnu()}}));
    EXPECT_EQ(option_value(app, 2).branch, (ChainBranch{.chain = 1, .branch = 0}));
}

TEST(ConditionEdits, ANewBlockDoesNotJoinAChainOfSeveralBranches) {
    auto pending = set(with_full_chain(), 1, {.block = NewBlock{msvc()}});
    const auto app = target_of(pending, "app");
    ASSERT_EQ(app.chains.size(), 2U);
    EXPECT_EQ(app.chains[1], (ChainConditions{msvc()}));
    EXPECT_EQ(option_value(app, 1).branch, (ChainBranch{.chain = 1, .branch = 0}));
}

TEST(ConditionEdits, ANewElseifGoesBeforeTheElseAndTheElseValuesFollowIt) {
    const auto app = target_of(with_full_chain(), "app");
    EXPECT_EQ(app.chains, (std::vector<ChainConditions>{{msvc(), gnu(), std::nullopt}}));
    EXPECT_EQ(option_value(app, 0).branch, (ChainBranch{.chain = 0, .branch = 0}));
    EXPECT_EQ(option_value(app, 2).branch, (ChainBranch{.chain = 0, .branch = 1}));
    EXPECT_EQ(option_value(app, 3).branch, (ChainBranch{.chain = 0, .branch = 2}));
}

TEST(ConditionEdits, ANewElseifWithoutElseGoesAtTheEnd) {
    auto pending = set(sample_pending(), 0, {.block = NewBlock{msvc()}});
    pending = set(pending, 2, {.block = ChainBranchRequest{.chain = 0, .condition = gnu()}});
    pending = set(pending, 3, {.block = ChainBranchRequest{.chain = 0, .condition = clang()}});
    const auto app = target_of(pending, "app");
    EXPECT_EQ(app.chains, (std::vector<ChainConditions>{{msvc(), gnu(), clang()}}));
    EXPECT_EQ(option_value(app, 3).branch, (ChainBranch{.chain = 0, .branch = 2}));
}

TEST(ConditionEdits, AnElseifWithTheConditionOfABranchJoinsIt) {
    auto pending = set(with_full_chain(), 1, {.block = ChainBranchRequest{.chain = 0, .condition = gnu()}});
    pending = set(pending, 4, {.block = ChainBranchRequest{.chain = 0, .condition = msvc()}});
    const auto app = target_of(pending, "app");
    EXPECT_EQ(app.chains, (std::vector<ChainConditions>{{msvc(), gnu(), std::nullopt}}));
    EXPECT_EQ(option_value(app, 1).branch, (ChainBranch{.chain = 0, .branch = 1}));
    EXPECT_EQ(option_value(app, 4).branch, (ChainBranch{.chain = 0, .branch = 0}));
}

TEST(ConditionEdits, AnExistingElseIsJoined) {
    const auto pending = set(with_full_chain(), 4, {.block = ChainBranchRequest{.chain = 0}});
    const auto app = target_of(pending, "app");
    EXPECT_EQ(app.chains, (std::vector<ChainConditions>{{msvc(), gnu(), std::nullopt}}));
    EXPECT_EQ(option_value(app, 4).branch, (ChainBranch{.chain = 0, .branch = 2}));
}

TEST(ConditionEdits, AcceptanceOneChainWithTwoValuesAndAnElse) {
    auto pending = set(sample_pending(), 0, {.block = NewBlock{msvc()}});
    pending = set(pending, 1, {.block = NewBlock{msvc()}});
    pending = set(pending, 2, {.block = ChainBranchRequest{.chain = 0}});
    const auto app = target_of(pending, "app");
    EXPECT_EQ(app.chains, (std::vector<ChainConditions>{{msvc(), std::nullopt}}));
    EXPECT_EQ(option_value(app, 1).branch, (ChainBranch{.chain = 0, .branch = 0}));
    EXPECT_EQ(option_value(app, 2).branch, (ChainBranch{.chain = 0, .branch = 1}));
    pending = *set_directory_condition(pending, "tests", option("ENABLE_TESTS"));
    EXPECT_EQ(pending.project.directories()[2].condition, option("ENABLE_TESTS"));
}

TEST(ConditionEdits, ALockedValueIsRefused) {
    expect_refused(sample_pending(), 5, {.block = NewBlock{msvc()}});
}

TEST(ConditionEdits, AnExternalTargetIsRefused) {
    const auto pending = sample_pending();
    EXPECT_FALSE(set_condition(pending, "zlib", SettingCategory::CompileOptions, 0, {.block = NewBlock{msvc()}}));
    EXPECT_FALSE(set_condition(pending, "nothing", SettingCategory::CompileOptions, 0, {.block = NoBlock{}}));
}

TEST(ConditionEdits, AValueOutOfRangeOrAChainThatDoesNotExistIsRefused) {
    expect_refused(sample_pending(), 9, {.block = NoBlock{}});
    expect_refused(sample_pending(), 0, {.block = ChainBranchRequest{.chain = 0}});
}

TEST(ConditionEdits, AnUndeclaredOptionIsRefused) {
    expect_refused(sample_pending(), 0, {.block = NewBlock{option("UNKNOWN")}});
    expect_refused(with_full_chain(), 1, {.block = ChainBranchRequest{.chain = 0, .condition = option("UNKNOWN")}});
}

TEST(ConditionEdits, ADeclaredOptionIsAccepted) {
    const auto pending = set(sample_pending(), 0, {.block = NewBlock{option("ENABLE_TESTS")}});
    EXPECT_EQ(target_of(pending, "app").chains, (std::vector<ChainConditions>{{option("ENABLE_TESTS")}}));
}

TEST(ConditionEdits, AnEmptyListIsRefused) {
    expect_refused(sample_pending(), 0, {.block = NewBlock{{.compiler = CompilerTerm{}}}});
    expect_refused(sample_pending(), 0, {.block = NewBlock{{.platform = PlatformTerm{}}}});
    expect_refused(sample_pending(), 0, {.block = NoBlock{}, .configuration = ConfigurationTerm{}});
}

TEST(ConditionEdits, ANewBlockOrElseifWithNoTermIsRefused) {
    expect_refused(sample_pending(), 0, {.block = NewBlock{}});
    expect_refused(with_full_chain(), 1, {.block = ChainBranchRequest{.chain = 0, .condition = BlockCondition{}}});
}

TEST(ConditionEdits, ARefusedRequestGivesAMessage) {
    const auto result =
        set_condition(sample_pending(), "app", SettingCategory::CompileOptions, 5, {.block = NewBlock{msvc()}});
    ASSERT_FALSE(result.has_value());
    EXPECT_FALSE(result.error().empty());
}

TEST(DirectoryConditionEdits, TheConditionIsSetAndRemoved) {
    const BlockCondition condition{.option = OptionTerm{.name = "ENABLE_TESTS", .negated = true},
                                   .platform = PlatformTerm{.platforms = {Platform::Linux}}};
    auto result = set_directory_condition(sample_pending(), "tests", condition);
    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_EQ(result->project.directories()[2].condition, condition);
    EXPECT_TRUE(result->changed_directories.contains("tests"));
    EXPECT_EQ(result->project.options().size(), 1U);
    result = set_directory_condition(*result, "tests", std::nullopt);
    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_EQ(result->project.directories()[2].condition, std::nullopt);
    EXPECT_TRUE(result->changed_directories.contains("tests"));
}

TEST(DirectoryConditionEdits, RefusedForTheTopLevelAnExternalOrANonEditableDirectory) {
    const auto pending = sample_pending();
    EXPECT_FALSE(set_directory_condition(pending, ".", msvc()));
    EXPECT_FALSE(set_directory_condition(pending, "external", msvc()));
    EXPECT_FALSE(set_directory_condition(pending, "locked", msvc()));
    EXPECT_FALSE(set_directory_condition(pending, "nothing", msvc()));
}

TEST(DirectoryConditionEdits, RefusedForAnUndeclaredOptionAnEmptyListOrNoTerm) {
    const auto pending = sample_pending();
    EXPECT_FALSE(set_directory_condition(pending, "tests", option("UNKNOWN")));
    EXPECT_FALSE(set_directory_condition(pending, "tests", BlockCondition{.compiler = CompilerTerm{}}));
    EXPECT_FALSE(set_directory_condition(pending, "tests", BlockCondition{.platform = PlatformTerm{}}));
    EXPECT_FALSE(set_directory_condition(pending, "tests", BlockCondition{}));
}

namespace {

// The Qt warnings printed while `run` runs.
template <class Run>
std::vector<std::string> qt_warnings_of(Run run) {
    static std::vector<std::string> warnings;
    warnings.clear();
    const auto previous = qInstallMessageHandler([](QtMsgType, const QMessageLogContext&, const QString& message) {
        warnings.push_back(message.toStdString());
    });
    run();
    qInstallMessageHandler(previous);
    return warnings;
}

}  // namespace

TEST(ConditionEdits, ARefusalWithoutArgumentPrintsNoQtWarning) {
    const auto warnings = qt_warnings_of([] {
        const auto pending = sample_pending();
        EXPECT_EQ(set_condition(pending, "app", SettingCategory::CompileOptions, 0,
                                {.block = NewBlock{{.compiler = CompilerTerm{}}}})
                      .error(),
                  "The compiler term lists no compiler");
        EXPECT_EQ(set_condition(pending, "app", SettingCategory::CompileOptions, 0, {.block = NewBlock{}}).error(),
                  "The condition has no term");
        EXPECT_EQ(set_condition(pending, "app", SettingCategory::CompileOptions, 0,
                                {.block = NoBlock{}, .configuration = ConfigurationTerm{}})
                      .error(),
                  "The configuration term lists no configuration");
        EXPECT_EQ(set_directory_condition(pending, ".", msvc()).error(),
                  "The top-level directory cannot have a condition");
    });

    EXPECT_EQ(warnings, std::vector<std::string>{});
}
