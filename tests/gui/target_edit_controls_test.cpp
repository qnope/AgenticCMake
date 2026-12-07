#include <algorithm>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include <QModelIndexList>

#include "gui/target_edit_controls.h"
#include "model/pending_project.h"
#include "model/project.h"
#include "model/target_details_model.h"
#include "tool/command_stack.h"
#include "tool/edit_commands.h"
#include "tool/precompile_reuse_edits.h"
#include "tool/project_edits.h"
#include "tool/project_tools.h"

using namespace agentic_cmake;
using gui::LinkKind;
using model::CallLock;
using model::Directory;
using model::PendingProject;
using model::Project;
using model::SettingCategory;
using model::SettingValue;
using model::Target;
using model::TargetDetailsModel;
using model::TargetType;
using model::Visibility;

namespace {

SettingValue unlocked(std::string value) {
    return {.value = std::move(value),
            .visibility = Visibility::Private,
            .call = {.file = "CMakeLists.txt", .line = 2}};
}

SettingValue locked(std::string value) {
    return {.value = std::move(value),
            .visibility = Visibility::Private,
            .call = {.file = "CMakeLists.txt", .line = 3, .lock = CallLock::Written}};
}

// app links core, fmt::fmt and ${LIBS} (locked) and has the definitions A, B and IN_IF (locked); core, in lib/,
// links spdlog::spdlog; tool links core through its alias demo::core and is not editable; fmt::fmt is external.
PendingProject sample_pending() {
    Target app{.name = "app", .type = TargetType::Executable, .definition_file = "CMakeLists.txt", .editable = true};
    app.declared.links = {unlocked("core"), unlocked("fmt::fmt"), locked("${LIBS}")};
    app.declared.compile_definitions = {unlocked("A"), unlocked("B"), locked("IN_IF")};
    Target core{.name = "core", .type = TargetType::StaticLibrary, .directory = 1, .editable = true};
    core.declared.links = {unlocked("spdlog::spdlog")};
    Target tool{.name = "tool", .type = TargetType::Executable};
    tool.declared.links = {unlocked("demo::core")};
    Target iface{.name = "iface", .type = TargetType::InterfaceLibrary, .editable = true};
    return {.source_folder = "/work/proj",
            .project = Project{{Directory{.source_path = ".", .subdirectories = {1},
                                          .targets = {"app", "tool", "iface", "fmt::fmt"}},
                                Directory{.source_path = "lib", .parent = 0, .targets = {"core"}}},
                               {app, core, tool, iface, Target{.name = "fmt::fmt", .external = true}},
                               {{"demo::core", "core"}}}};
}

std::vector<std::string> names(const std::vector<gui::LinkCandidate>& candidates, LinkKind kind) {
    std::vector<std::string> result;
    for (const auto& candidate : candidates) {
        if (candidate.kind == kind) {
            result.push_back(candidate.name);
        }
    }
    return result;
}

class EditControlsTest : public testing::Test {
protected:
    // The row (column `column`) of the declared value `value` of app.
    QModelIndex value_row(const QString& value, int column = TargetDetailsModel::ValueColumn) const {
        return details_.find([&](const model::DetailsNode& node) {
                                 return node.category && QString::fromStdString(node.text) == value;
                             })
            .siblingAtColumn(column);
    }

    tool::CommandStack stack_;
    tool::EditSession session_{stack_, sample_pending()};
    TargetDetailsModel details_{session_.pending(), session_.loaded(), "app",
                                [](const std::string&, const model::ValueEdit&) { return true; }};
};

}  // namespace

TEST(TargetEditControls, AddMenuOffersEveryCategorySourcesFirstLinksLast) {
    const auto entries = gui::add_menu_entries();

    ASSERT_EQ(entries.size(), 9U);
    EXPECT_EQ(entries.front().category, SettingCategory::Sources);
    EXPECT_EQ(entries.front().text, QString("Sources…"));
    EXPECT_EQ(entries[1].category, SettingCategory::IncludeDirectories);
    EXPECT_EQ(entries[2].category, SettingCategory::CompileDefinitions);
    EXPECT_EQ(entries[3].category, SettingCategory::CompileOptions);
    EXPECT_EQ(entries[4].category, SettingCategory::CompileFeatures);
    EXPECT_EQ(entries[7].category, SettingCategory::Aliases);
    EXPECT_EQ(entries[7].text, QString("Alias"));
    EXPECT_EQ(entries.back().category, SettingCategory::Links);
    EXPECT_EQ(entries.back().text, QString("Links"));
}

TEST(TargetEditControls, LinkCandidatesAreTheOtherProjectTargetsTheLinkedImportedTargetsAndAVcpkgPackage) {
    const auto candidates = gui::link_candidates(sample_pending(), "app");

    EXPECT_EQ(names(candidates, LinkKind::Target), (std::vector<std::string>{"core", "tool", "iface"}));
    EXPECT_EQ(names(candidates, LinkKind::Imported), (std::vector<std::string>{"fmt::fmt", "spdlog::spdlog"}));
    ASSERT_FALSE(candidates.empty());
    EXPECT_EQ(candidates.back().kind, LinkKind::VcpkgPackage);
    EXPECT_EQ(candidates.back().text, QString("vcpkg package…"));
    EXPECT_EQ(candidates.front().text, QString("core"));
}

TEST(TargetEditControls, AliasEntryIsEnabledOnlyForAnEditableLibraryOrExecutable) {
    const auto alias_enabled = [](const Target& target) {
        return gui::add_entry_enabled(SettingCategory::Aliases, target);
    };

    EXPECT_TRUE(alias_enabled({.name = "app", .type = TargetType::Executable, .editable = true}));
    EXPECT_TRUE(alias_enabled({.name = "core", .type = TargetType::StaticLibrary, .editable = true}));
    EXPECT_TRUE(alias_enabled({.name = "iface", .type = TargetType::InterfaceLibrary, .editable = true}));
    EXPECT_FALSE(alias_enabled({.name = "docs", .type = TargetType::Utility, .editable = true}));
    EXPECT_FALSE(alias_enabled({.name = "fmt::fmt", .type = TargetType::StaticLibrary, .external = true}));
    EXPECT_FALSE(alias_enabled({.name = "tool", .type = TargetType::Executable}));
    EXPECT_TRUE(gui::add_entry_enabled(SettingCategory::CompileOptions,
                                       {.name = "docs", .type = TargetType::Utility, .editable = true}));
}

TEST(TargetEditControls, ProposedAliasIsTheTargetInTheProjectNamespace) {
    const auto sample = sample_pending();
    const PendingProject named{.source_folder = "/work/proj",
                               .project = Project{sample.project.directories(), sample.project.targets(),
                                                  sample.project.aliases(), "Demo"}};

    EXPECT_EQ(gui::proposed_alias(named, "core"), "Demo::core");
    EXPECT_EQ(gui::proposed_alias(sample, "core"), "core_alias");
}

TEST(TargetEditControls, ProposedAliasGetsANumberSuffixWhenTaken) {
    auto targets = sample_pending().project.targets();
    targets[1].declared.aliases = {{.value = "Demo::core", .visibility = Visibility::None}};
    targets[2].declared.aliases = {{.value = "Demo::core_2", .visibility = Visibility::None}};
    const PendingProject alias_taken{.project = Project{{}, targets, {}, "Demo"}};
    const PendingProject target_taken{.project = Project{{}, {Target{.name = "app"}, Target{.name = "app_alias"}}}};

    EXPECT_EQ(gui::proposed_alias(alias_taken, "core"), "Demo::core_3");
    EXPECT_EQ(gui::proposed_alias(target_taken, "app"), "app_alias_2");
}

TEST(TargetEditControls, LinkCandidatesNameAProjectTargetByItsFirstAlias) {
    auto pending = sample_pending();
    auto targets = pending.project.targets();
    targets[1].declared.aliases = {{.value = "Demo::core", .visibility = Visibility::None},
                                   {.value = "other::core", .visibility = Visibility::None}};
    pending.project = Project{pending.project.directories(), targets, pending.project.aliases(), "Demo"};

    const auto candidates = gui::link_candidates(pending, "app");

    EXPECT_EQ(names(candidates, LinkKind::Target), (std::vector<std::string>{"Demo::core", "tool", "iface"}));
    EXPECT_EQ(candidates.front().text, QString("Demo::core"));
}

TEST(TargetEditControls, NewValuesArePrivateExceptOnAnInterfaceLibrary) {
    EXPECT_EQ(gui::default_visibility(TargetType::Executable), Visibility::Private);
    EXPECT_EQ(gui::default_visibility(TargetType::StaticLibrary), Visibility::Private);
    EXPECT_EQ(gui::default_visibility(TargetType::InterfaceLibrary), Visibility::Interface);
}

TEST(TargetEditControls, ChosenSourceIsRelativeToTheTargetDirectory) {
    const auto pending = sample_pending();

    EXPECT_EQ(gui::target_folder(pending, "core"), std::filesystem::path("/work/proj/lib"));
    EXPECT_EQ(gui::source_path(pending, "core", "/work/proj/lib/src/a.cpp"), "src/a.cpp");
    EXPECT_EQ(gui::source_path(pending, "core", "/work/proj/main.cpp"), "../main.cpp");
    EXPECT_EQ(gui::source_path(pending, "app", "/work/proj/main.cpp"), "main.cpp");
}

TEST_F(EditControlsTest, RemovableValuesKeepTheLockedAndTheCategoryRowsOut) {
    const QModelIndexList selected{value_row("A"), value_row("A", TargetDetailsModel::VisibilityColumn),
                                   value_row("IN_IF"), value_row("${LIBS}"), value_row("B"),
                                   value_row("A").parent()};

    const auto removable = gui::removable_values(details_, selected);

    ASSERT_EQ(removable.size(), 2U);
    EXPECT_TRUE(std::ranges::all_of(removable, [](const gui::ValueRef& ref) {
        return ref.category == SettingCategory::CompileDefinitions;
    }));
}

TEST_F(EditControlsTest, RemovingSelectedValuesThroughTheToolsRemovesOnlyTheUnlockedOnes) {
    const QModelIndexList selected{value_row("A"), value_row("IN_IF"), value_row("B"), value_row("core")};
    tool::ProjectTools tools{{}};
    tools.loaded({.kind = tool::LoadKind::Open, .project = sample_pending().project, .source_folder = "/work/proj"});

    ASSERT_TRUE(tools.remove_values("app", gui::removable_values(details_, selected)).has_value());

    const auto app = tools.target("app");
    ASSERT_TRUE(app.has_value());
    EXPECT_EQ(app->declared.compile_definitions, (std::vector<SettingValue>{locked("IN_IF")}));
    EXPECT_EQ(app->declared.links, (std::vector<SettingValue>{unlocked("fmt::fmt"), locked("${LIBS}")}));
}

TEST_F(EditControlsTest, ApplyAndCancelAreEnabledOnlyWhileEditsArePending) {
    EXPECT_FALSE(gui::edit_controls(&session_, "app", false, false).apply);
    EXPECT_FALSE(gui::edit_controls(&session_, "app", false, false).cancel);

    ASSERT_TRUE(session_.push_edit("Add", [](const PendingProject& pending) {
        return tool::add_value(pending, "app", SettingCategory::CompileOptions, "-g", Visibility::Private);
    }));

    EXPECT_TRUE(gui::edit_controls(&session_, "app", false, false).apply);
    EXPECT_TRUE(gui::edit_controls(&session_, "app", false, false).cancel);

    session_.cancel();

    EXPECT_FALSE(gui::edit_controls(&session_, "app", false, false).apply);
}

TEST_F(EditControlsTest, HeaderIsEditableOnlyWhenTheTargetNameAndTypeAre) {
    const auto app = gui::edit_controls(&session_, "app", false, false);
    EXPECT_TRUE(app.name);
    EXPECT_TRUE(app.type);
    EXPECT_TRUE(app.add);

    const auto tool = gui::edit_controls(&session_, "tool", false, false);
    EXPECT_FALSE(tool.name);
    EXPECT_FALSE(tool.type);
    EXPECT_TRUE(tool.add);
}

TEST_F(EditControlsTest, RemoveIsEnabledOnlyWithRemovableValuesSelected) {
    EXPECT_FALSE(gui::edit_controls(&session_, "app", false, false).remove);
    EXPECT_TRUE(gui::edit_controls(&session_, "app", false, true).remove);
}

TEST_F(EditControlsTest, ReadOnlyOrNoSessionDisablesEveryControl) {
    ASSERT_TRUE(session_.push_edit("Add", [](const PendingProject& pending) {
        return tool::add_value(pending, "app", SettingCategory::CompileOptions, "-g", Visibility::Private);
    }));
    const gui::EditControls none{};

    EXPECT_EQ(gui::edit_controls(&session_, "app", true, true), none);
    EXPECT_EQ(gui::edit_controls(nullptr, "app", false, true), none);
}

TEST_F(EditControlsTest, ExternalTargetOnlyKeepsApplyAndCancel) {
    ASSERT_TRUE(session_.push_edit("Add", [](const PendingProject& pending) {
        return tool::add_value(pending, "app", SettingCategory::CompileOptions, "-g", Visibility::Private);
    }));
    const gui::EditControls project_wide{.apply = true, .cancel = true};

    EXPECT_EQ(gui::edit_controls(&session_, "fmt::fmt", false, true), project_wide);
    EXPECT_EQ(gui::edit_controls(&session_, "missing", false, true), project_wide);
}

namespace {

SettingValue header(std::string value, Visibility visibility = Visibility::Private) {
    auto header = unlocked(std::move(value));
    header.visibility = visibility;
    return header;
}

// The sample project where core has the precompiled header <vector> and iface the header <map> INTERFACE.
PendingProject precompile_pending() {
    auto pending = sample_pending();
    auto targets = pending.project.targets();
    targets[1].declared.precompile_headers = {header("<vector>")};
    targets[3].declared.precompile_headers = {header("<map>", Visibility::Interface)};
    pending.project = Project{pending.project.directories(), targets, pending.project.aliases()};
    return pending;
}

// The "Reuse from" row of the details.
QModelIndex reuse_row(const TargetDetailsModel& details) {
    return details.find(
        [](const model::DetailsNode& node) { return node.member == &model::TargetSettings::precompile_reuse; });
}

class PrecompileEditTest : public testing::Test {
protected:
    [[nodiscard]] model::Target target(std::string_view name) const {
        return *session_.pending().project.find_target(name);
    }

    tool::CommandStack stack_;
    tool::EditSession session_{stack_, precompile_pending()};
};

}  // namespace

TEST(TargetEditControls, AddMenuOffersAPrecompiledHeaderAndAReuseAfterTheCompileFeatures) {
    const auto entries = gui::add_menu_entries();

    ASSERT_EQ(entries.size(), 9U);
    EXPECT_EQ(entries[5].category, SettingCategory::PrecompileHeaders);
    EXPECT_EQ(entries[5].text, QString("Precompiled header…"));
    EXPECT_FALSE(entries[5].reuse);
    EXPECT_EQ(entries[6].category, SettingCategory::PrecompileHeaders);
    EXPECT_EQ(entries[6].text, QString("Reuse precompiled headers from…"));
    EXPECT_TRUE(entries[6].reuse);
}

TEST(TargetEditControls, AChosenPrecompiledHeaderIsRelativeToTheTargetDirectory) {
    const auto pending = sample_pending();

    EXPECT_EQ(gui::precompile_header_value(pending, "core", "/work/proj/lib/pch.h"), "pch.h");
    EXPECT_EQ(gui::precompile_header_value(pending, "core", "/work/proj/lib/src/pch.h"), "src/pch.h");
    EXPECT_EQ(gui::precompile_header_value(pending, "app", "/work/proj/lib/pch.h"), "lib/pch.h");
}

TEST(TargetEditControls, ATypedPrecompiledHeaderIsKeptAsTyped) {
    const auto pending = sample_pending();

    EXPECT_EQ(gui::precompile_header_value(pending, "core", "<vector>"), "<vector>");
    EXPECT_EQ(gui::precompile_header_value(pending, "core", "/work/proj/lib/<vector>"), "<vector>");
}

TEST_F(PrecompileEditTest, AnAddedPrecompiledHeaderIsPrivateWithItsUndoText) {
    ASSERT_TRUE(gui::push_precompile_header(session_, "app", "pch.h").has_value());
    ASSERT_TRUE(gui::push_precompile_header(session_, "app", "<vector>").has_value());

    EXPECT_EQ(target("app").declared.precompile_headers.size(), 2U);
    EXPECT_EQ(target("app").declared.precompile_headers[0].value, "pch.h");
    EXPECT_EQ(target("app").declared.precompile_headers[0].visibility, Visibility::Private);
    EXPECT_EQ(target("app").declared.precompile_headers[1].value, "<vector>");
    EXPECT_EQ(stack_.undo_text(), "Add precompiled header");
}

TEST_F(PrecompileEditTest, APrecompiledHeaderAddedToAnInterfaceLibraryIsInterface) {
    ASSERT_TRUE(gui::push_precompile_header(session_, "iface", "pch.h").has_value());

    ASSERT_EQ(target("iface").declared.precompile_headers.size(), 2U);
    EXPECT_EQ(target("iface").declared.precompile_headers[1].visibility, Visibility::Interface);
}

TEST_F(PrecompileEditTest, TheReuseChoicesAreTheTargetsTheReuseAccepts) {
    EXPECT_EQ(gui::reuse_choices(session_.pending(), "app"), (std::vector<std::string>{"core"}));
    EXPECT_TRUE(gui::reuse_choices(session_.pending(), "core").empty());
}

TEST_F(PrecompileEditTest, ChoosingAReusePushesItWithItsUndoText) {
    ASSERT_TRUE(gui::push_reuse(session_, "app", "core").has_value());

    ASSERT_EQ(target("app").declared.precompile_reuse.size(), 1U);
    EXPECT_EQ(target("app").declared.precompile_reuse.front().value, "core");
    EXPECT_EQ(stack_.undo_text(), "Reuse precompiled headers from core");
}

TEST_F(PrecompileEditTest, ARefusedReuseGivesItsMessageAndPushesNothing) {
    const auto done = gui::push_reuse(session_, "app", "app");

    ASSERT_FALSE(done.has_value());
    EXPECT_EQ(done.error(), tool::set_precompile_reuse(session_.pending(), "app", "app").error());
    EXPECT_FALSE(stack_.can_undo());
}

TEST_F(PrecompileEditTest, RemoveOnTheReuseRowRemovesTheReuseWithItsUndoText) {
    ASSERT_TRUE(gui::push_reuse(session_, "app", "core").has_value());
    const TargetDetailsModel details{session_.pending(), session_.loaded(), "app",
                                     [](const std::string&, const model::ValueEdit&) { return true; }};
    const auto reuse = reuse_row(details);
    ASSERT_TRUE(reuse.isValid());
    ASSERT_TRUE(gui::reuse_selected(details, {reuse}));
    EXPECT_FALSE(gui::reuse_selected(details, {reuse.parent()}));

    ASSERT_TRUE(gui::push_reuse_removal(session_, "app").has_value());

    EXPECT_TRUE(target("app").declared.precompile_reuse.empty());
    EXPECT_EQ(stack_.undo_text(), "Remove precompiled headers reuse");
}

TEST_F(PrecompileEditTest, ALockedReuseRowIsNotSelectedForRemoval) {
    auto pending = precompile_pending();
    auto targets = pending.project.targets();
    targets[0].declared.precompile_reuse = {locked("core")};
    pending.project = Project{pending.project.directories(), targets, pending.project.aliases()};
    const TargetDetailsModel details{pending, pending.project, "app",
                                     [](const std::string&, const model::ValueEdit&) { return true; }};
    const auto reuse = reuse_row(details);
    ASSERT_TRUE(reuse.isValid());

    EXPECT_FALSE(gui::reuse_selected(details, {reuse}));
}

TEST(TargetEditControls, RemoveOnTheReuseRowAndAValueRemovesBothWhileTheDetailsFollowTheEdits) {
    std::optional<TargetDetailsModel> details;
    tool::ProjectTools tools{{}};
    tools.loaded({.kind = tool::LoadKind::Open, .project = precompile_pending().project, .source_folder = "/work/proj"});
    ASSERT_TRUE(gui::push_reuse(*tools.session(), "app", "core").has_value());
    details.emplace(tools.session()->pending(), tools.session()->loaded(), "app",
                    [](const std::string&, const model::ValueEdit&) { return true; });
    tools.add_pending_listener([&] { details->set_pending(tools.session()->pending(), tools.session()->loaded()); });
    const auto value = details->find([](const model::DetailsNode& node) { return node.category && node.text == "A"; });
    const QModelIndexList selected{reuse_row(*details), value};

    ASSERT_TRUE(gui::remove_selected_rows(tools, "app", *details, selected).has_value());

    EXPECT_TRUE(tools.target("app")->declared.precompile_reuse.empty());
    EXPECT_EQ(tools.target("app")->declared.compile_definitions,
              (std::vector<SettingValue>{unlocked("B"), locked("IN_IF")}));
}
