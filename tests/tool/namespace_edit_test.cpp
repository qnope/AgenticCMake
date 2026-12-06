#include <gtest/gtest.h>

#include <algorithm>
#include <functional>
#include <set>
#include <string>
#include <vector>

#include "model/pending_project.h"
#include "model/project.h"
#include "tool/alias_name.h"
#include "tool/namespace_edit.h"

using namespace agentic_cmake::model;
using namespace agentic_cmake::tool;

namespace {

SettingValue link(std::string name, CallLock lock = CallLock::None) {
    return {.value = std::move(name),
            .visibility = Visibility::Private,
            .call = {.file = "CMakeLists.txt", .line = 2, .lock = lock}};
}

Target library(std::string name, TargetType type) {
    return Target{.name = std::move(name), .type = type, .definition_file = "CMakeLists.txt", .editable = true};
}

// The project `Demo` of the acceptance: the libraries `core` and `util`, the
// executable `app` linking `core`.
PendingProject acceptance_pending() {
    auto app = library("app", TargetType::Executable);
    app.dependencies = {"core"};
    app.declared.links = {link("core")};
    return PendingProject{
        .project =
            Project{{Directory{.source_path = ".", .targets = {"core", "util", "app"}}},
                    {library("core", TargetType::StaticLibrary), library("util", TargetType::StaticLibrary), app},
                    {},
                    "Demo"},
    };
}

// A library of every type, the utility `docs`, the non-editable `legacy`, the
// external `zlib`, and the executable `app` that links `core` unlocked,
// `shared` locked and `zlib`.
PendingProject every_kind_pending() {
    auto app = library("app", TargetType::Executable);
    app.dependencies = {"core", "shared", "zlib"};
    app.declared.links = {link("core"), link("shared", CallLock::Written), link("zlib")};
    auto legacy = library("legacy", TargetType::StaticLibrary);
    legacy.editable = false;
    auto zlib = library("zlib", TargetType::StaticLibrary);
    zlib.external = true;
    return PendingProject{
        .project = Project{{Directory{.source_path = "."}},
                           {library("core", TargetType::StaticLibrary), library("shared", TargetType::SharedLibrary),
                            library("module", TargetType::ModuleLibrary), library("object", TargetType::ObjectLibrary),
                            library("iface", TargetType::InterfaceLibrary), library("docs", TargetType::Utility),
                            legacy, zlib, app},
                           {},
                           "Demo"},
    };
}

// The acceptance project where `core` already has the alias `Demo::core`, and
// `app` still links `core`.
PendingProject core_aliased_pending() {
    const auto plain = acceptance_pending();
    auto targets = plain.project.targets();
    std::ranges::find(targets, std::string_view{"core"}, &Target::name)->declared.aliases = {
        SettingValue{.value = "Demo::core"}};
    auto pending = plain;
    pending.project = Project{plain.project.directories(), std::move(targets), {{"Demo::core", "core"}}, "Demo"};
    return pending;
}

const Target& target(const PendingProject& pending, std::string_view name) {
    return *std::ranges::find(pending.project.targets(), name, &Target::name);
}

std::vector<std::string> values(const std::vector<SettingValue>& settings) {
    std::vector<std::string> names;
    std::ranges::transform(settings, std::back_inserter(names), &SettingValue::value);
    return names;
}

std::vector<std::string> alias_names(const PendingProject& pending, std::string_view name) {
    return values(target(pending, name).declared.aliases);
}

std::vector<std::string> link_names(const PendingProject& pending, std::string_view name) {
    return values(target(pending, name).declared.links);
}

}  // namespace

TEST(NamespaceEdit, EachEditableLibraryGetsTheNamespaceAliasAndNoOtherTarget) {
    const auto result = add_namespace(every_kind_pending(), "Demo");
    ASSERT_TRUE(result.has_value()) << result.error();
    for (const auto* name : {"core", "shared", "module", "object", "iface"}) {
        SCOPED_TRACE(name);
        const auto alias = std::string{"Demo::"} + name;
        EXPECT_EQ(alias_names(*result, name), std::vector<std::string>{alias});
        EXPECT_EQ(result->project.aliases().at(alias), name);
        EXPECT_TRUE(result->changed_targets.contains(name));
    }
    for (const auto* name : {"docs", "legacy", "zlib", "app"}) {
        SCOPED_TRACE(name);
        EXPECT_TRUE(alias_names(*result, name).empty());
    }
    EXPECT_EQ(result->project.aliases().size(), 5U);
    EXPECT_EQ(result->project.name(), "Demo");
}

TEST(NamespaceEdit, UnlockedLinksToALibraryUseTheAliasAndLockedLinksStay) {
    const auto pending = every_kind_pending();
    const auto result = add_namespace(pending, "Demo");
    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_EQ(link_names(*result, "app"), (std::vector<std::string>{"Demo::core", "shared", "zlib"}));
    EXPECT_EQ(target(*result, "app").declared.links[1].call.lock, CallLock::Written);
    EXPECT_TRUE(result->changed_targets.contains("app"));
    for (const auto& before : pending.project.targets()) {
        EXPECT_EQ(target(*result, before.name).dependencies, before.dependencies) << before.name;
    }
}

TEST(NamespaceEdit, ALibraryThatAlreadyHasTheAliasIsSkipped) {
    const auto result = add_namespace(core_aliased_pending(), "Demo");
    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_EQ(alias_names(*result, "core"), std::vector<std::string>{"Demo::core"});
    EXPECT_EQ(alias_names(*result, "util"), std::vector<std::string>{"Demo::util"});
    EXPECT_EQ(link_names(*result, "app"), std::vector<std::string>{"core"});
    EXPECT_EQ(result->changed_targets, (std::set<std::string, std::less<>>{"util"}));
    EXPECT_EQ(result->project.aliases(), (Project::Aliases{{"Demo::core", "core"}, {"Demo::util", "util"}}));
}

TEST(NamespaceEdit, ANamespaceRefusedByTheSegmentRuleIsRefusedWithItsMessage) {
    for (const auto* ns : {"", "Demo::", "::Demo", "De mo", "Demo::::x"}) {
        SCOPED_TRACE(ns);
        const auto result = add_namespace(acceptance_pending(), ns);
        ASSERT_FALSE(result.has_value());
        EXPECT_EQ(result.error(), check_alias_segments(ns).error());
    }
}

TEST(NamespaceEdit, ANestedNamespaceIsAccepted) {
    const auto result = add_namespace(acceptance_pending(), "Acme::Demo");
    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_EQ(alias_names(*result, "core"), std::vector<std::string>{"Acme::Demo::core"});
}

TEST(NamespaceEdit, NoLibraryToChangeIsRefused) {
    const auto once = add_namespace(acceptance_pending(), "Demo");
    ASSERT_TRUE(once.has_value()) << once.error();
    const auto twice = add_namespace(*once, "Demo");
    ASSERT_FALSE(twice.has_value());
    EXPECT_EQ(twice.error(), "Every library is already in the namespace Demo");

    auto only_app = acceptance_pending();
    only_app.project = Project{{}, {library("app", TargetType::Executable)}, {}, "Demo"};
    const auto none = add_namespace(only_app, "Demo");
    ASSERT_FALSE(none.has_value());
    EXPECT_EQ(none.error(), "Every library is already in the namespace Demo");
}

TEST(NamespaceEdit, AnAliasNameThatIsAlreadyATargetIsRefused) {
    auto pending = acceptance_pending();
    auto targets = pending.project.targets();
    targets.push_back(library("Demo::util", TargetType::StaticLibrary));
    targets.back().editable = false;
    pending.project = Project{pending.project.directories(), std::move(targets), {}, "Demo"};
    const auto result = add_namespace(pending, "Demo");
    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error(), check_alias_name(pending, "Demo::util").error());
}

TEST(NamespaceEdit, AnAliasNameThatIsAnAliasOfAnotherTargetIsRefused) {
    auto pending = acceptance_pending();
    auto targets = pending.project.targets();
    std::ranges::find(targets, std::string_view{"core"}, &Target::name)->declared.aliases = {
        SettingValue{.value = "Demo::util"}};
    pending.project = Project{pending.project.directories(), std::move(targets), {{"Demo::util", "core"}}, "Demo"};
    const auto result = add_namespace(pending, "Demo");
    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error(), check_alias_name(pending, "Demo::util").error());
}

TEST(NamespaceEdit, AcceptanceAddTheNamespaceDemo) {
    const auto pending = acceptance_pending();
    const auto result = add_namespace(pending, "Demo");
    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_EQ(alias_names(*result, "core"), std::vector<std::string>{"Demo::core"});
    EXPECT_EQ(alias_names(*result, "util"), std::vector<std::string>{"Demo::util"});
    EXPECT_EQ(link_names(*result, "app"), std::vector<std::string>{"Demo::core"});
    EXPECT_TRUE(alias_names(*result, "app").empty());
    EXPECT_EQ(target(*result, "app").dependencies, std::vector<std::string>{"core"});
    EXPECT_EQ(result->changed_targets, (std::set<std::string, std::less<>>{"app", "core", "util"}));
}
