#include <string>

#include <gtest/gtest.h>

#include "model/pending_project.h"
#include "model/project.h"
#include "tool/alias_name.h"

using agentic_cmake::model::PendingProject;
using agentic_cmake::model::Project;
using agentic_cmake::model::SettingValue;
using agentic_cmake::model::Target;
using agentic_cmake::model::TargetType;
using agentic_cmake::tool::check_alias_name;
using agentic_cmake::tool::check_alias_segments;

namespace {

const std::string CharacterMessage = "The alias name has a character that CMake does not accept";

// A project with the library `core`, aliased `Demo::core` in the map of the project, and the executable `app`,
// whose declared alias `App::main` is pending (not yet in the map).
PendingProject demo_project() {
    Target core{.name = "core", .type = TargetType::StaticLibrary};
    Target app{.name = "app", .type = TargetType::Executable};
    core.declared.aliases.push_back(SettingValue{.value = "Demo::core"});
    app.declared.aliases.push_back(SettingValue{.value = "App::main"});
    return PendingProject{.project = Project{{}, {core, app}, {{"Demo::core", "core"}}, "Demo"}};
}

}  // namespace

TEST(AliasName, NamesOfSegmentsSeparatedByDoubleColonsAreAccepted) {
    const auto project = demo_project();

    EXPECT_TRUE(check_alias_name(project, "Demo::app").has_value());
    EXPECT_TRUE(check_alias_name(project, "core_alias").has_value());
    EXPECT_TRUE(check_alias_name(project, "A.b+c-d::x_1").has_value());
}

TEST(AliasName, EmptyNameIsRefused) {
    const auto checked = check_alias_name(demo_project(), "");

    ASSERT_FALSE(checked.has_value());
    EXPECT_EQ(checked.error(), "The alias name is empty");
}

TEST(AliasName, EmptySegmentOrForbiddenCharacterIsRefused) {
    const auto project = demo_project();

    for (const std::string name : {"::core", "core::", "Demo::::core", "Demo core", "Demo:core", "a/b"}) {
        const auto checked = check_alias_name(project, name);
        ASSERT_FALSE(checked.has_value()) << name;
        EXPECT_EQ(checked.error(), CharacterMessage) << name;
    }
}

TEST(AliasName, NameOfATargetIsRefused) {
    const auto checked = check_alias_name(demo_project(), "app");

    ASSERT_FALSE(checked.has_value());
    EXPECT_EQ(checked.error(), "app is already a target or an alias");
}

TEST(AliasName, NameOfAnAliasOfTheProjectIsRefused) {
    const auto checked = check_alias_name(demo_project(), "Demo::core");

    ASSERT_FALSE(checked.has_value());
    EXPECT_EQ(checked.error(), "Demo::core is already a target or an alias");
}

TEST(AliasName, NameOfAPendingAliasIsRefused) {
    const auto checked = check_alias_name(demo_project(), "App::main");

    ASSERT_FALSE(checked.has_value());
    EXPECT_EQ(checked.error(), "App::main is already a target or an alias");
}

TEST(AliasName, SegmentRuleAloneChecksANamespace) {
    EXPECT_TRUE(check_alias_segments("Demo::Sub").has_value());
    EXPECT_TRUE(check_alias_segments("core").has_value());

    const auto trailing = check_alias_segments("Demo::");
    ASSERT_FALSE(trailing.has_value());
    EXPECT_EQ(trailing.error(), CharacterMessage);
    const auto empty = check_alias_segments("");
    ASSERT_FALSE(empty.has_value());
    EXPECT_EQ(empty.error(), "The alias name is empty");
}
