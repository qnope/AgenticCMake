#include <expected>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "cmake/cmake_cache.h"
#include "tool/command.h"  // the CommandStack of the test destroys its commands
#include "tool/command_stack.h"
#include "tool/variable_editing.h"

using agentic_cmake::cmake::CacheEntry;
using agentic_cmake::tool::CommandStack;
using agentic_cmake::tool::VariableEditing;

namespace {

using NameValues = std::vector<std::pair<std::string, std::string>>;

NameValues name_values(const std::vector<CacheEntry>& entries) {
    NameValues pairs;
    for (const auto& entry : entries) {
        pairs.emplace_back(entry.name, entry.value);
    }
    return pairs;
}

std::vector<CacheEntry> loaded_entries() {
    return {CacheEntry{.name = "CMAKE_BUILD_TYPE", .type = "STRING", .value = "Debug"},
            CacheEntry{.name = "OPT", .type = "BOOL", .value = "OFF"}};
}

// A VariableEditing on CMAKE_BUILD_TYPE=Debug and OPT=OFF, whose reconfigures are recorded.
class VariableEditingTest : public ::testing::Test {
protected:
    VariableEditingTest() { editing.set_entries(loaded_entries()); }

    CommandStack stack;
    std::vector<NameValues> reconfigures;
    VariableEditing editing{stack, [this](const std::vector<CacheEntry>& changes) {
                                reconfigures.push_back(name_values(changes));
                            }};
};

}  // namespace

TEST_F(VariableEditingTest, SetVariableMakesTheValuePendingAndPushesSetName) {
    ASSERT_TRUE(editing.set_variable("CMAKE_BUILD_TYPE", "Release").has_value());

    EXPECT_EQ(name_values(editing.changes()), (NameValues{{"CMAKE_BUILD_TYPE", "Release"}}));
    EXPECT_TRUE(editing.has_changes());
    EXPECT_EQ(stack.undo_text(), "Set CMAKE_BUILD_TYPE");

    stack.undo();
    EXPECT_FALSE(editing.has_changes());
    EXPECT_TRUE(editing.changes().empty());

    stack.redo();
    EXPECT_EQ(name_values(editing.changes()), (NameValues{{"CMAKE_BUILD_TYPE", "Release"}}));
}

TEST_F(VariableEditingTest, SetVariableTellsTheListeners) {
    int calls = 0;
    editing.add_listener([&calls] { ++calls; });

    ASSERT_TRUE(editing.set_variable("OPT", "ON").has_value());

    EXPECT_EQ(calls, 1);
}

TEST_F(VariableEditingTest, ConfigureRunsBothPendingValuesAndPushesConfigure) {
    ASSERT_TRUE(editing.set_variable("CMAKE_BUILD_TYPE", "Release").has_value());
    ASSERT_TRUE(editing.set_variable("OPT", "ON").has_value());

    editing.configure_variables();

    EXPECT_EQ(reconfigures, (std::vector<NameValues>{{{"CMAKE_BUILD_TYPE", "Release"}, {"OPT", "ON"}}}));
    EXPECT_EQ(stack.undo_text(), "Configure");
    EXPECT_FALSE(editing.has_changes());
}

TEST_F(VariableEditingTest, UndoOfConfigureReconfiguresWithTheValuesBeforeAndMakesThemPendingAgain) {
    ASSERT_TRUE(editing.set_variable("CMAKE_BUILD_TYPE", "Release").has_value());
    ASSERT_TRUE(editing.set_variable("OPT", "ON").has_value());
    editing.configure_variables();

    stack.undo();

    ASSERT_EQ(reconfigures.size(), 2U);
    EXPECT_EQ(reconfigures[1], (NameValues{{"CMAKE_BUILD_TYPE", "Debug"}, {"OPT", "OFF"}}));
    EXPECT_EQ(name_values(editing.changes()), (NameValues{{"CMAKE_BUILD_TYPE", "Release"}, {"OPT", "ON"}}));
}

TEST_F(VariableEditingTest, ConfigureWithNothingPendingPushesNothing) {
    editing.configure_variables();

    EXPECT_TRUE(reconfigures.empty());
    EXPECT_FALSE(stack.can_undo());
}

// A3 of the task.
TEST_F(VariableEditingTest, SetConfigureAndUndoTwice) {
    ASSERT_TRUE(editing.set_variable("CMAKE_BUILD_TYPE", "Release").has_value());
    editing.configure_variables();
    ASSERT_EQ(reconfigures, (std::vector<NameValues>{{{"CMAKE_BUILD_TYPE", "Release"}}}));
    editing.set_entries({CacheEntry{.name = "CMAKE_BUILD_TYPE", .type = "STRING", .value = "Release"},
                         CacheEntry{.name = "OPT", .type = "BOOL", .value = "OFF"}});  // the reload

    stack.undo();
    EXPECT_EQ(name_values(editing.changes()), (NameValues{{"CMAKE_BUILD_TYPE", "Release"}}));
    editing.set_entries(loaded_entries());  // the reload of the undo
    EXPECT_EQ(name_values(editing.changes()), (NameValues{{"CMAKE_BUILD_TYPE", "Release"}}));

    stack.undo();
    EXPECT_FALSE(editing.has_changes());
    EXPECT_EQ(name_values(editing.entries()), (NameValues{{"CMAKE_BUILD_TYPE", "Debug"}, {"OPT", "OFF"}}));
}

TEST_F(VariableEditingTest, DiscardDropsThePendingValues) {
    ASSERT_TRUE(editing.set_variable("CMAKE_BUILD_TYPE", "Release").has_value());
    ASSERT_TRUE(editing.set_variable("OPT", "ON").has_value());

    editing.discard_variables();

    EXPECT_FALSE(editing.has_changes());
    EXPECT_EQ(name_values(editing.entries()), (NameValues{{"CMAKE_BUILD_TYPE", "Debug"}, {"OPT", "OFF"}}));
}

TEST_F(VariableEditingTest, NewEntriesKeepAPendingValueOnlyWhenTheEntryStillExistsAndDiffers) {
    ASSERT_TRUE(editing.set_variable("CMAKE_BUILD_TYPE", "Release").has_value());
    ASSERT_TRUE(editing.set_variable("OPT", "ON").has_value());

    editing.set_entries({CacheEntry{.name = "CMAKE_BUILD_TYPE", .type = "STRING", .value = "MinSizeRel"},
                         CacheEntry{.name = "OTHER", .type = "STRING", .value = "x"}});

    EXPECT_EQ(name_values(editing.changes()), (NameValues{{"CMAKE_BUILD_TYPE", "Release"}}));

    editing.set_entries({CacheEntry{.name = "CMAKE_BUILD_TYPE", .type = "STRING", .value = "Release"}});

    EXPECT_FALSE(editing.has_changes());
}

TEST_F(VariableEditingTest, SettingBackTheLoadedValueRemovesThePendingValue) {
    ASSERT_TRUE(editing.set_variable("CMAKE_BUILD_TYPE", "Release").has_value());
    ASSERT_TRUE(editing.set_variable("OPT", "ON").has_value());

    ASSERT_TRUE(editing.set_variable("CMAKE_BUILD_TYPE", "Debug").has_value());

    EXPECT_EQ(name_values(editing.changes()), (NameValues{{"OPT", "ON"}}));
}

namespace {

// A VariableEditing on OPT=OFF (BOOL), CACHE_INT=x (INTERNAL) and NAME=a (STRING).
class VariableEditingCheckTest : public ::testing::Test {
protected:
    VariableEditingCheckTest() {
        editing.set_entries({CacheEntry{.name = "OPT", .type = "BOOL", .value = "OFF"},
                             CacheEntry{.name = "CACHE_INT", .type = "INTERNAL", .value = "x"},
                             CacheEntry{.name = "NAME", .type = "STRING", .value = "a"}});
    }

    // Checks that setting the value is refused with a message, with nothing pending and nothing pushed.
    void expect_refused(const std::string& name, const std::string& value) {
        const auto result = editing.set_variable(name, value);
        ASSERT_FALSE(result.has_value()) << name << "=" << value;
        EXPECT_FALSE(result.error().empty());
        EXPECT_FALSE(editing.has_changes());
        EXPECT_FALSE(stack.can_undo());
    }

    CommandStack stack;
    VariableEditing editing{stack, [](const std::vector<CacheEntry>&) {}};
};

}  // namespace

// A1 of the task.
TEST_F(VariableEditingCheckTest, TrueOnABoolMakesOnPending) {
    ASSERT_TRUE(editing.set_variable("OPT", "true").has_value());

    EXPECT_EQ(name_values(editing.changes()), (NameValues{{"OPT", "ON"}}));
    EXPECT_EQ(stack.undo_text(), "Set OPT");
}

TEST_F(VariableEditingCheckTest, UnknownNameIsRefusedWithAMessageNamingIt) {
    const auto result = editing.set_variable("MISSING", "1");

    ASSERT_FALSE(result.has_value());
    EXPECT_NE(result.error().find("MISSING"), std::string::npos) << result.error();
    EXPECT_FALSE(stack.can_undo());
}

TEST_F(VariableEditingCheckTest, RefusedValuesPushNothing) {
    expect_refused("OPT", "maybe");
    expect_refused("CACHE_INT", "y");
    expect_refused("MISSING", "1");
    expect_refused("NAME", "a");
    expect_refused("OPT", "off");
}

TEST_F(VariableEditingCheckTest, ARefusedValueLeavesTheUndoStackAsItWas) {
    ASSERT_TRUE(editing.set_variable("NAME", "b").has_value());

    EXPECT_FALSE(editing.set_variable("OPT", "maybe").has_value());

    EXPECT_EQ(stack.undo_text(), "Set NAME");
    EXPECT_EQ(name_values(editing.changes()), (NameValues{{"NAME", "b"}}));
    stack.undo();
    EXPECT_FALSE(stack.can_undo());
}
