#include <gtest/gtest.h>

#include "gui/namespace_dialog.h"
#include "tool/alias_name.h"

using namespace agentic_cmake;
using namespace agentic_cmake::gui;

TEST(NamespaceDialogState, FieldIsPrefilledWithTheProjectName) {
    EXPECT_EQ(initial_namespace_state("Demo").field_text, "Demo");
}

TEST(NamespaceDialogState, ProjectNameThatPassesTheSegmentRuleEnablesOk) {
    const auto state = initial_namespace_state("Demo");
    EXPECT_TRUE(state.ok_enabled);
    EXPECT_EQ(state.error, "");
}

TEST(NamespaceDialogState, NestedNamespaceEnablesOk) {
    EXPECT_TRUE(namespace_state("Demo::sub").ok_enabled);
}

TEST(NamespaceDialogState, TrailingSeparatorDisablesOkAndShowsTheError) {
    const auto state = namespace_state("Demo::");
    EXPECT_FALSE(state.ok_enabled);
    EXPECT_EQ(state.error, tool::check_alias_segments("Demo::").error());
    EXPECT_NE(state.error, "");
}

TEST(NamespaceDialogState, CharacterCMakeDoesNotAcceptDisablesOkAndShowsTheError) {
    const auto state = namespace_state("De mo");
    EXPECT_FALSE(state.ok_enabled);
    EXPECT_EQ(state.error, tool::check_alias_segments("De mo").error());
}

TEST(NamespaceDialogState, EmptyProjectNameGivesAnEmptyFieldAndDisablesOk) {
    const auto state = initial_namespace_state("");
    EXPECT_EQ(state.field_text, "");
    EXPECT_FALSE(state.ok_enabled);
    EXPECT_EQ(state.error, tool::check_alias_segments("").error());
}

TEST(NamespaceDialogState, OkGivesTheNamespaceTyped) {
    EXPECT_EQ(namespace_state("Acme::tools").ns, "Acme::tools");
}

TEST(NamespaceDialogState, OkGivesTheNamespaceTypedWithoutItsSurroundingSpaces) {
    const auto state = namespace_state("  Acme ");
    EXPECT_EQ(state.ns, "Acme");
    EXPECT_TRUE(state.ok_enabled);
}
