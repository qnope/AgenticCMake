#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <vector>

#include "gui/value_condition_dialog.h"
#include "model/project.h"
#include "tool/condition_edits.h"
#include "tool/option_edits.h"

using namespace agentic_cmake;
using namespace agentic_cmake::gui;
using cmake::BlockCondition;
using cmake::Compiler;
using cmake::CompilerTerm;
using cmake::Configuration;
using cmake::ConfigurationTerm;
using cmake::OptionTerm;
using cmake::Platform;
using cmake::PlatformTerm;
using model::SettingCategory;
using tool::ChainBranchRequest;
using tool::ConditionRequest;
using tool::NewBlock;
using tool::NoBlock;

namespace {

BlockCondition msvc() { return {.compiler = CompilerTerm{.compilers = {Compiler::Msvc}}}; }

model::SettingValue unlocked(std::string value) {
    return {.value = std::move(value), .visibility = model::Visibility::Private,
            .call = {.file = "app/CMakeLists.txt"}};
}

// `app` has the chain `if(MSVC)` holding /W4 and `else()` holding -O0; -Wall is unconditional and -Wextra is
// only in Debug, outside any block. The option ENABLE_TESTS is declared; the directory `tests` has the
// condition `ENABLE_TESTS`, `docs` none.
model::PendingProject sample_pending() {
    model::Target app{.name = "app", .type = model::TargetType::Executable, .directory = 1, .editable = true};
    app.chains = {{msvc(), std::nullopt}};
    auto w4 = unlocked("/W4");
    w4.branch = model::ChainBranch{.chain = 0, .branch = 0};
    auto o0 = unlocked("-O0");
    o0.branch = model::ChainBranch{.chain = 0, .branch = 1};
    auto wextra = unlocked("-Wextra");
    wextra.configuration = ConfigurationTerm{.configurations = {Configuration::Debug}, .negated = true};
    app.declared.compile_options = {w4, unlocked("-Wall"), o0, wextra};
    const BlockCondition enable_tests{.option = OptionTerm{.name = "ENABLE_TESTS"}};
    return model::PendingProject{
        .source_folder = "/nonexistent/agentic_cmake_value_condition_dialog_test",
        .project = model::Project{
            {model::Directory{.source_path = ".", .subdirectories = {1, 2, 3}, .condition_editable = true},
             model::Directory{.source_path = "app", .parent = 0, .targets = {"app"}, .condition_editable = true},
             model::Directory{.source_path = "tests", .parent = 0, .condition = enable_tests,
                              .condition_editable = true},
             model::Directory{.source_path = "docs", .parent = 0, .condition_editable = true}},
            {app},
            {},
            {},
            {},
            {model::DeclaredOption{.name = "ENABLE_TESTS", .file = "CMakeLists.txt", .line = 2, .editable = true}}},
    };
}

ConditionSubject value_subject(std::size_t index) {
    return ValueSubject{.target = "app", .category = SettingCategory::CompileOptions, .index = index};
}

const ConditionSubject Wall = value_subject(1);
const ConditionSubject Tests = DirectorySubject{.source_path = "tests"};
const ConditionSubject Docs = DirectorySubject{.source_path = "docs"};

ValueConditionContent content_of(const ConditionSubject& subject) {
    return condition_content(sample_pending(), subject);
}

std::vector<std::string> labels(const std::vector<BlockChoice>& choices) {
    std::vector<std::string> texts;
    for (const auto& choice : choices) {
        texts.push_back(choice.label);
    }
    return texts;
}

}  // namespace

// The content of the dialog

TEST(ValueConditionContent, ValueModeHasTheChainsOfTheTargetAndTheDeclaredOptions) {
    const auto content = content_of(Wall);
    EXPECT_EQ(content.mode, ConditionMode::Value);
    EXPECT_EQ(content.chains, (std::vector<cmake::ChainConditions>{{msvc(), std::nullopt}}));
    EXPECT_EQ(content.options, (std::vector<std::string>{"ENABLE_TESTS"}));
    EXPECT_EQ(content.current, ConditionRequest{});
}

TEST(ValueConditionContent, ValueInABranchHasThisBranchAndItsConfigurationAsCurrentCondition) {
    EXPECT_EQ(content_of(value_subject(0)).current,
              (ConditionRequest{.block = ChainBranchRequest{.chain = 0, .condition = msvc()}}));
    EXPECT_EQ(content_of(value_subject(2)).current, (ConditionRequest{.block = ChainBranchRequest{.chain = 0}}));
    EXPECT_EQ(content_of(value_subject(3)).current,
              (ConditionRequest{.configuration = ConfigurationTerm{.configurations = {Configuration::Debug},
                                                                   .negated = true}}));
}

TEST(ValueConditionContent, DirectoryModeHasNoChainAndItsConditionAsANewBlock) {
    const auto content = content_of(Tests);
    EXPECT_EQ(content.mode, ConditionMode::Directory);
    EXPECT_TRUE(content.chains.empty());
    EXPECT_EQ(content.options, (std::vector<std::string>{"ENABLE_TESTS"}));
    EXPECT_EQ(content.current,
              (ConditionRequest{.block = NewBlock{{.option = OptionTerm{.name = "ENABLE_TESTS"}}}}));
    EXPECT_EQ(content_of(Docs).current, ConditionRequest{});
}

// Block choices

TEST(BlockChoices, ValueModeOffersNoneNewBlockAndOneBranchChoicePerChain) {
    const auto choices = block_choices(content_of(Wall));
    EXPECT_EQ(labels(choices), (std::vector<std::string>{"None", "New block", "Branch of block 1 (MSVC)"}));
    ASSERT_EQ(choices.size(), 3U);
    EXPECT_EQ(choices[0].kind, BlockChoiceKind::None);
    EXPECT_EQ(choices[1].kind, BlockChoiceKind::NewBlock);
    EXPECT_EQ(choices[2].kind, BlockChoiceKind::Branch);
    EXPECT_EQ(choices[2].chain, 0U);
}

TEST(BlockChoices, DirectoryModeOffersOnlyNoneAndNewBlock) {
    EXPECT_EQ(labels(block_choices(content_of(Tests))), (std::vector<std::string>{"None", "New block"}));
}

TEST(BranchChoices, AreElseifAndElse) {
    EXPECT_EQ(branch_choices(), (std::vector<std::string>{"elseif", "else"}));
}

// The form filled with the current condition

TEST(ConditionForm, UnconditionalValueChoosesNoneWithNoTerm) {
    const auto form = condition_form(content_of(Wall));
    EXPECT_EQ(form.block, 0U);
    EXPECT_FALSE(form.option_term.enabled);
    EXPECT_FALSE(form.compiler_term.enabled);
    EXPECT_FALSE(form.platform_term.enabled);
    EXPECT_FALSE(form.configuration_term.enabled);
}

TEST(ConditionForm, ValueInTheIfBranchChoosesItsBlockWithElseifAndTheTermsOfTheIf) {
    const auto form = condition_form(content_of(value_subject(0)));
    EXPECT_EQ(form.block, 2U);
    EXPECT_EQ(form.branch, BranchChoice::ElseIf);
    EXPECT_TRUE(form.compiler_term.enabled);
    EXPECT_FALSE(form.compiler_term.negated);
    EXPECT_EQ(form.compilers, (std::set<Compiler>{Compiler::Msvc}));
    EXPECT_FALSE(form.option_term.enabled);
    EXPECT_FALSE(form.platform_term.enabled);
}

TEST(ConditionForm, ValueInTheElseBranchChoosesItsBlockWithElse) {
    const auto form = condition_form(content_of(value_subject(2)));
    EXPECT_EQ(form.block, 2U);
    EXPECT_EQ(form.branch, BranchChoice::Else);
}

TEST(ConditionForm, ConfigurationTermIsFilledWithItsNot) {
    const auto form = condition_form(content_of(value_subject(3)));
    EXPECT_EQ(form.block, 0U);
    EXPECT_TRUE(form.configuration_term.enabled);
    EXPECT_TRUE(form.configuration_term.negated);
    EXPECT_EQ(form.configurations, (std::set<Configuration>{Configuration::Debug}));
}

TEST(ConditionForm, DirectoryConditionChoosesNewBlockWithItsOption) {
    const auto form = condition_form(content_of(Tests));
    EXPECT_EQ(form.block, 1U);
    EXPECT_TRUE(form.option_term.enabled);
    EXPECT_FALSE(form.option_term.negated);
    EXPECT_EQ(form.option, "ENABLE_TESTS");
}

TEST(ConditionForm, NegatedTermsOfEveryKindAreFilled) {
    auto content = content_of(Docs);
    content.current = {.block = NewBlock{{.option = OptionTerm{.name = "ENABLE_TESTS", .negated = true},
                                          .compiler = CompilerTerm{.compilers = {Compiler::Gnu, Compiler::Clang},
                                                                   .negated = true},
                                          .platform = PlatformTerm{.platforms = {Platform::Apple}, .negated = true}}}};
    const auto form = condition_form(content);
    EXPECT_TRUE(form.option_term.negated);
    EXPECT_TRUE(form.compiler_term.negated);
    EXPECT_EQ(form.compilers, (std::set<Compiler>{Compiler::Gnu, Compiler::Clang}));
    EXPECT_TRUE(form.platform_term.enabled);
    EXPECT_TRUE(form.platform_term.negated);
    EXPECT_EQ(form.platforms, (std::set<Platform>{Platform::Apple}));
}

// The request built from the form

TEST(ConditionRequestFromForm, TheFilledFormGivesBackTheCurrentCondition) {
    for (const auto& subject : {value_subject(0), value_subject(1), value_subject(2), value_subject(3), Tests, Docs}) {
        const auto content = content_of(subject);
        EXPECT_EQ(condition_request(content, condition_form(content)), content.current);
    }
}

TEST(ConditionRequestFromForm, ElseOfTheChainGivesTheRequestOfTheElseBranch) {
    const auto content = content_of(Wall);
    auto form = condition_form(content);
    form.block = 2;
    form.branch = BranchChoice::Else;
    form.compiler_term = {.enabled = true};
    form.compilers = {Compiler::Gnu};
    EXPECT_EQ(condition_request(content, form), (ConditionRequest{.block = ChainBranchRequest{.chain = 0}}));
}

TEST(ConditionRequestFromForm, NewBlockGivesTheEnabledTermsWithTheirNot) {
    const auto content = content_of(Wall);
    auto form = condition_form(content);
    form.block = 1;
    form.option_term = {.enabled = true, .negated = true};
    form.option = "ENABLE_TESTS";
    form.platform_term = {.enabled = true};
    form.platforms = {Platform::Windows, Platform::Linux};
    form.compiler_term = {.enabled = false, .negated = true};
    form.compilers = {Compiler::Msvc};
    form.configuration_term = {.enabled = true};
    form.configurations = {Configuration::Release};
    EXPECT_EQ(condition_request(content, form),
              (ConditionRequest{
                  .block = NewBlock{{.option = OptionTerm{.name = "ENABLE_TESTS", .negated = true},
                                     .platform = PlatformTerm{.platforms = {Platform::Windows, Platform::Linux}}}},
                  .configuration = ConfigurationTerm{.configurations = {Configuration::Release}}}));
}

TEST(ConditionRequestFromForm, ElseifGivesTheBranchWithItsCondition) {
    const auto content = content_of(Wall);
    auto form = condition_form(content);
    form.block = 2;
    form.branch = BranchChoice::ElseIf;
    form.compiler_term = {.enabled = true};
    form.compilers = {Compiler::Gnu, Compiler::Clang};
    EXPECT_EQ(condition_request(content, form),
              (ConditionRequest{.block = ChainBranchRequest{
                                    .chain = 0,
                                    .condition = BlockCondition{.compiler = CompilerTerm{
                                                                    .compilers = {Compiler::Gnu, Compiler::Clang}}}}}));
}

TEST(ConditionRequestFromForm, DirectoryModeHasNoConfigurationTerm) {
    const auto content = content_of(Docs);
    auto form = condition_form(content);
    form.configuration_term = {.enabled = true};
    form.configurations = {Configuration::Debug};
    EXPECT_EQ(condition_request(content, form).configuration, std::nullopt);
}

TEST(ConditionFieldsEnabled, BranchOnlyForABranchChoiceTermsNotForNoneNorElse) {
    const auto content = content_of(Wall);
    auto form = condition_form(content);
    EXPECT_EQ(condition_fields_enabled(content, form), (ConditionFieldsEnabled{.configuration = true}));
    form.block = 1;
    EXPECT_EQ(condition_fields_enabled(content, form), (ConditionFieldsEnabled{.terms = true, .configuration = true}));
    form.block = 2;
    form.branch = BranchChoice::ElseIf;
    EXPECT_EQ(condition_fields_enabled(content, form),
              (ConditionFieldsEnabled{.branch = true, .terms = true, .configuration = true}));
    form.branch = BranchChoice::Else;
    EXPECT_EQ(condition_fields_enabled(content, form), (ConditionFieldsEnabled{.branch = true, .configuration = true}));
}

TEST(ConditionFieldsEnabled, DirectoryModeHasNoConfiguration) {
    const auto content = content_of(Tests);
    EXPECT_EQ(condition_fields_enabled(content, condition_form(content)), (ConditionFieldsEnabled{.terms = true}));
}

// OK enabled only when B14 or B15 accepts the request

TEST(ConditionValidation, ElseOfTheChainOfWallEnablesOkWithNoError) {
    const auto state = condition_validation(sample_pending(), Wall,
                                            {.block = ChainBranchRequest{.chain = 0}});
    EXPECT_TRUE(state.ok_enabled);
    EXPECT_EQ(state.error, "");
}

TEST(ConditionValidation, NewBlockWithNoTermDisablesOkWithTheErrorOfB14) {
    const ConditionRequest request{.block = NewBlock{}};
    const auto state = condition_validation(sample_pending(), Wall, request);
    EXPECT_FALSE(state.ok_enabled);
    EXPECT_NE(state.error, "");
    EXPECT_EQ(state.error,
              tool::set_condition(sample_pending(), "app", SettingCategory::CompileOptions, 1, request).error());
}

TEST(ConditionValidation, EmptyCompilerListDisablesOk) {
    const ConditionRequest request{.block = NewBlock{{.compiler = CompilerTerm{}}}};
    EXPECT_FALSE(condition_validation(sample_pending(), Wall, request).ok_enabled);
}

TEST(ConditionValidation, DirectoryNewBlockWithAnOptionEnablesOk) {
    const ConditionRequest request{.block = NewBlock{{.option = OptionTerm{.name = "ENABLE_TESTS"}}}};
    EXPECT_TRUE(condition_validation(sample_pending(), Docs, request).ok_enabled);
    EXPECT_TRUE(condition_validation(sample_pending(), Tests, ConditionRequest{}).ok_enabled);
}

TEST(ConditionValidation, DirectoryWithAnUndeclaredOptionDisablesOkWithTheErrorOfB15) {
    const BlockCondition condition{.option = OptionTerm{.name = "UNKNOWN"}};
    const auto state = condition_validation(sample_pending(), Docs, {.block = NewBlock{condition}});
    EXPECT_FALSE(state.ok_enabled);
    EXPECT_NE(state.error, "");
    EXPECT_EQ(state.error, tool::set_directory_condition(sample_pending(), "docs", condition).error());
}

TEST(DirectoryCondition, NoneIsNoConditionAndNewBlockItsCondition) {
    EXPECT_EQ(directory_condition(ConditionRequest{}), std::nullopt);
    EXPECT_EQ(directory_condition({.block = NewBlock{msvc()}}), msvc());
}

// The option combo, after "New option…" pushed an option

TEST(OptionChoices, ListTheDeclaredOptionsWithTheSelectedOne) {
    const auto choices = option_choices(sample_pending(), "ENABLE_TESTS");
    EXPECT_EQ(choices.names, (std::vector<std::string>{"ENABLE_TESTS"}));
    EXPECT_EQ(choices.selected, 0);
    EXPECT_EQ(option_choices(sample_pending(), "").selected, -1);
}

TEST(OptionChoices, AfterAPushTheNewOptionIsListedAndSelected) {
    const auto pushed = tool::create_option(sample_pending(), {.name = "WITH_DOCS", .help = "Docs"});
    ASSERT_TRUE(pushed.has_value()) << pushed.error();
    const auto choices = option_choices(*pushed, "WITH_DOCS");
    EXPECT_EQ(choices.names, (std::vector<std::string>{"ENABLE_TESTS", "WITH_DOCS"}));
    EXPECT_EQ(choices.selected, 1);
}

TEST(OptionChoices, ThePushedOptionIsAcceptedInTheRequest) {
    const auto pushed = tool::create_option(sample_pending(), {.name = "WITH_DOCS", .help = "", .default_on = false});
    ASSERT_TRUE(pushed.has_value());
    const ConditionRequest request{.block = NewBlock{{.option = OptionTerm{.name = "WITH_DOCS"}}}};
    EXPECT_FALSE(condition_validation(sample_pending(), Wall, request).ok_enabled);
    EXPECT_TRUE(condition_validation(*pushed, Wall, request).ok_enabled);
}
