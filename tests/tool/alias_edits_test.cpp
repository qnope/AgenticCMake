#include <gtest/gtest.h>

#include <algorithm>
#include <functional>
#include <string>
#include <vector>

#include "tool/alias_name.h"
#include "tool/project_edits.h"

using namespace agentic_cmake::model;
using namespace agentic_cmake::tool;

namespace {

SettingValue value(std::string text, CallLock lock = CallLock::None, Visibility visibility = Visibility::None) {
    return {.value = std::move(text),
            .visibility = visibility,
            .call = {.file = "CMakeLists.txt", .line = 2, .lock = lock}};
}

SettingValue link(std::string name, CallLock lock = CallLock::None) {
    return value(std::move(name), lock, Visibility::Private);
}

// The project `Demo`: the library `core`, the executable `app` that links `core`, the utility `docs`, the
// non-editable library `legacy` and the external `zlib`.
PendingProject plain_pending() {
    Target core{
        .name = "core", .type = TargetType::StaticLibrary, .definition_file = "CMakeLists.txt", .editable = true};
    Target app{.name = "app",
               .type = TargetType::Executable,
               .dependencies = {"core"},
               .definition_file = "CMakeLists.txt",
               .editable = true};
    app.declared.links = {link("core")};
    Target docs{.name = "docs", .type = TargetType::Utility, .definition_file = "CMakeLists.txt", .editable = true};
    Target legacy{.name = "legacy", .type = TargetType::StaticLibrary, .definition_file = "CMakeLists.txt"};
    Target zlib{.name = "zlib", .type = TargetType::StaticLibrary, .external = true};
    return PendingProject{
        .project = Project{{Directory{.source_path = ".", .targets = {"core", "app", "docs", "legacy"}}},
                           {core, app, docs, legacy, zlib},
                           {},
                           "Demo"},
    };
}

// The plain project where `core` has the alias `Demo::core` (with this lock), that `app` links unlocked and
// `plugin`, a new library, links with `link_lock`.
PendingProject aliased_pending(CallLock alias_lock = CallLock::None, CallLock link_lock = CallLock::None) {
    const auto plain = plain_pending();
    auto targets = plain.project.targets();
    for (auto& changed : targets) {
        if (changed.name == "core") {
            changed.declared.aliases = {value("Demo::core", alias_lock)};
        } else if (changed.name == "app") {
            changed.declared.links = {link("Demo::core")};
        }
    }
    Target plugin{.name = "plugin",
                  .type = TargetType::SharedLibrary,
                  .dependencies = {"core"},
                  .definition_file = "CMakeLists.txt",
                  .editable = true};
    plugin.declared.links = {link("Demo::core", link_lock)};
    targets.push_back(plugin);
    auto pending = plain;
    pending.project = Project{plain.project.directories(), std::move(targets), {{"Demo::core", "core"}}, "Demo"};
    return pending;
}

const Target& target(const PendingProject& pending, std::string_view name) {
    return *std::ranges::find(pending.project.targets(), name, &Target::name);
}

std::vector<std::string> alias_names(const PendingProject& pending, std::string_view name) {
    std::vector<std::string> names;
    std::ranges::transform(target(pending, name).declared.aliases, std::back_inserter(names), &SettingValue::value);
    return names;
}

std::vector<std::string> link_names(const PendingProject& pending, std::string_view name) {
    std::vector<std::string> names;
    std::ranges::transform(target(pending, name).declared.links, std::back_inserter(names), &SettingValue::value);
    return names;
}

void expect_refused(const EditResult& result) {
    ASSERT_FALSE(result.has_value());
    EXPECT_FALSE(result.error().empty());
}

}  // namespace

TEST(AliasEdits, AddingAnAliasAppendsItToTheTargetAndMapsIt) {
    const auto result = add_value(plain_pending(), "core", SettingCategory::Aliases, "Demo::core", Visibility::None);
    ASSERT_TRUE(result.has_value()) << result.error();
    const auto& aliases = target(*result, "core").declared.aliases;
    ASSERT_EQ(aliases.size(), 1U);
    EXPECT_EQ(aliases[0].value, "Demo::core");
    EXPECT_EQ(aliases[0].visibility, Visibility::None);
    EXPECT_EQ(aliases[0].call.lock, CallLock::None);
    EXPECT_EQ(result->project.aliases(), (Project::Aliases{{"Demo::core", "core"}}));
    EXPECT_EQ(result->changed_targets, (std::set<std::string, std::less<>>{"core"}));
    EXPECT_EQ(result->project.name(), "Demo");
}

TEST(AliasEdits, AddingAnAliasToAnExecutableAppendsIt) {
    const auto result = add_value(plain_pending(), "app", SettingCategory::Aliases, "Demo::app", Visibility::None);
    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_EQ(alias_names(*result, "app"), std::vector<std::string>{"Demo::app"});
    EXPECT_EQ(result->project.aliases().at("Demo::app"), "app");
}

TEST(AliasEdits, AddingAnAliasRefusedByTheNameCheckChangesNothingAndGivesItsMessage) {
    const auto pending = aliased_pending();
    for (const auto* name : {"", "Demo core", "Demo::", "app", "Demo::core"}) {
        SCOPED_TRACE(name);
        const auto result = add_value(pending, "app", SettingCategory::Aliases, name, Visibility::None);
        ASSERT_FALSE(result.has_value());
        EXPECT_EQ(result.error(), check_alias_name(pending, name).error());
    }
}

TEST(AliasEdits, RenamingAnAliasRenamesItAndEveryUnlockedLinkToIt) {
    const auto result = change_value(aliased_pending(), "core", SettingCategory::Aliases, 0, "Demo::base");
    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_EQ(alias_names(*result, "core"), std::vector<std::string>{"Demo::base"});
    EXPECT_EQ(result->project.aliases(), (Project::Aliases{{"Demo::base", "core"}}));
    EXPECT_EQ(link_names(*result, "app"), std::vector<std::string>{"Demo::base"});
    EXPECT_EQ(link_names(*result, "plugin"), std::vector<std::string>{"Demo::base"});
    EXPECT_EQ(target(*result, "app").dependencies, std::vector<std::string>{"core"});
    EXPECT_EQ(result->changed_targets, (std::set<std::string, std::less<>>{"app", "core", "plugin"}));
    EXPECT_EQ(result->project.name(), "Demo");
}

TEST(AliasEdits, RenamingAnAliasToANameRefusedByTheNameCheckChangesNothingAndGivesItsMessage) {
    const auto pending = aliased_pending();
    for (const auto* name : {"", "Demo::base!", "::base", "app"}) {
        SCOPED_TRACE(name);
        const auto result = change_value(pending, "core", SettingCategory::Aliases, 0, name);
        ASSERT_FALSE(result.has_value());
        EXPECT_EQ(result.error(), check_alias_name(pending, name).error());
    }
}

TEST(AliasEdits, RemovingAnAliasRemovesItAndLinksTheUnlockedLinksToTheTarget) {
    const auto result = remove_value(aliased_pending(), "core", SettingCategory::Aliases, 0);
    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_TRUE(target(*result, "core").declared.aliases.empty());
    EXPECT_TRUE(result->project.aliases().empty());
    EXPECT_EQ(link_names(*result, "app"), std::vector<std::string>{"core"});
    EXPECT_EQ(link_names(*result, "plugin"), std::vector<std::string>{"core"});
    EXPECT_EQ(result->changed_targets, (std::set<std::string, std::less<>>{"app", "core", "plugin"}));
    EXPECT_EQ(result->project.name(), "Demo");
}

TEST(AliasEdits, EditingALockedAliasIsRefused) {
    for (const auto lock : {CallLock::Written, CallLock::Block, CallLock::OtherFile}) {
        SCOPED_TRACE(static_cast<int>(lock));
        const auto pending = aliased_pending(lock);
        expect_refused(change_value(pending, "core", SettingCategory::Aliases, 0, "Demo::base"));
        expect_refused(remove_value(pending, "core", SettingCategory::Aliases, 0));
    }
}

TEST(AliasEdits, AddingAnAliasToAUtilityExternalOrNonEditableTargetIsRefused) {
    for (const auto* name : {"docs", "zlib", "legacy", "missing"}) {
        SCOPED_TRACE(name);
        expect_refused(add_value(plain_pending(), name, SettingCategory::Aliases, "Demo::x", Visibility::None));
    }
}

TEST(AliasEdits, RenamingOrRemovingAnAliasNamedByALockedLinkIsRefused) {
    const auto pending = aliased_pending(CallLock::None, CallLock::Written);
    expect_refused(change_value(pending, "core", SettingCategory::Aliases, 0, "Demo::base"));
    expect_refused(remove_value(pending, "core", SettingCategory::Aliases, 0));
}

TEST(AliasEdits, EditingAnAliasThatDoesNotExistIsRefused) {
    expect_refused(change_value(aliased_pending(), "core", SettingCategory::Aliases, 1, "Demo::base"));
    expect_refused(remove_value(aliased_pending(), "core", SettingCategory::Aliases, 1));
}

TEST(AliasEdits, ChangingTheVisibilityOfAnAliasIsRefused) {
    for (const auto visibility : {Visibility::Public, Visibility::None}) {
        expect_refused(change_visibility(aliased_pending(), "core", SettingCategory::Aliases, 0, visibility));
        expect_refused(apply_value_edit(aliased_pending(),
                                        ValueEdit{.target = "core",
                                                  .category = SettingCategory::Aliases,
                                                  .change = visibility}));
    }
}

TEST(AliasEdits, AcceptanceAddRenameThenRemoveAnAlias) {
    const auto added = add_value(plain_pending(), "core", SettingCategory::Aliases, "Demo::core", Visibility::None);
    ASSERT_TRUE(added.has_value()) << added.error();
    EXPECT_TRUE(added->changed_targets.contains("core"));
    auto linked = *added;
    auto targets = added->project.targets();
    std::ranges::find(targets, std::string_view{"app"}, &Target::name)->declared.links = {link("Demo::core")};
    linked.project = Project{added->project.directories(), std::move(targets), added->project.aliases(),
                             added->project.name()};
    const auto renamed = change_value(linked, "core", SettingCategory::Aliases, 0, "Demo::base");
    ASSERT_TRUE(renamed.has_value()) << renamed.error();
    EXPECT_EQ(link_names(*renamed, "app"), std::vector<std::string>{"Demo::base"});
    EXPECT_TRUE(renamed->changed_targets.contains("app"));
    const auto removed = remove_value(*renamed, "core", SettingCategory::Aliases, 0);
    ASSERT_TRUE(removed.has_value()) << removed.error();
    EXPECT_EQ(link_names(*removed, "app"), std::vector<std::string>{"core"});
    EXPECT_TRUE(removed->project.aliases().empty());
    EXPECT_EQ(removed->changed_targets, (std::set<std::string, std::less<>>{"app", "core"}));
}
