#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "cmake/cmake_cache.h"
#include "cmake/configure_command.h"
#include "model/command_stack.h"
#include "model/variables_model.h"

using agentic_cmake::cmake::CacheEntry;
using agentic_cmake::cmake::configure_command_for_build;
using agentic_cmake::model::CommandStack;
using agentic_cmake::model::VariablesModel;

namespace {

using Arguments = std::vector<std::string>;

constexpr int ARow = 0;
constexpr int BRow = 1;

// A model of A (BOOL, OFF) and B (STRING, "old") whose edits go on the stack of the test.
class VariableCommandsTest : public ::testing::Test {
protected:
    VariableCommandsTest() { model.set_command_stack(stack); }

    QString value(int row) const { return model.data(model.index(row, VariablesModel::ValueColumn)).toString(); }
    bool is_bold(int row) const { return model.data(model.index(row, VariablesModel::ValueColumn), Qt::FontRole).toBool(); }

    void check_a() {
        ASSERT_TRUE(model.setData(model.index(ARow, VariablesModel::ValueColumn), static_cast<int>(Qt::Checked),
                                  Qt::CheckStateRole));
    }

    void set_b(const QString& text) {
        ASSERT_TRUE(model.setData(model.index(BRow, VariablesModel::ValueColumn), text, Qt::EditRole));
    }

    // A fake runner: records the -D arguments cmake would get for each configure.
    VariablesModel::ConfigureFunction runner() {
        return [this](const std::vector<CacheEntry>& changes) {
            auto arguments = configure_command_for_build("build", {}, changes).arguments;
            arguments.pop_back();  // the build folder
            runs.push_back(arguments);
        };
    }

    CommandStack stack;
    VariablesModel model{{CacheEntry{.name = "A", .type = "BOOL", .value = "OFF"},
                          CacheEntry{.name = "B", .type = "STRING", .value = "old"}}};
    std::vector<Arguments> runs;
};

}  // namespace

TEST_F(VariableCommandsTest, SetDataPushesACommandThatUndoesAndRedoesTheValueAndItsBoldState) {
    set_b("new");
    EXPECT_EQ(stack.undo_text(), "Change B");

    stack.undo();
    EXPECT_EQ(value(BRow), "old");
    EXPECT_FALSE(is_bold(BRow));
    EXPECT_FALSE(model.has_changes());

    stack.redo();
    EXPECT_EQ(value(BRow), "new");
    EXPECT_TRUE(is_bold(BRow));
    EXPECT_TRUE(model.has_changes());
}

TEST_F(VariableCommandsTest, UndoOfTheSecondEditKeepsTheFirstPending) {
    check_a();
    set_b("new");

    stack.undo();

    EXPECT_EQ(value(BRow), "old");
    EXPECT_FALSE(is_bold(BRow));
    EXPECT_EQ(value(ARow), "ON");
    EXPECT_TRUE(is_bold(ARow));
}

TEST_F(VariableCommandsTest, ReadOnlyModelPushesNothing) {
    model.set_read_only(true);

    EXPECT_FALSE(model.setData(model.index(ARow, VariablesModel::ValueColumn), static_cast<int>(Qt::Checked),
                               Qt::CheckStateRole));
    EXPECT_FALSE(model.setData(model.index(BRow, VariablesModel::ValueColumn), QString("new"), Qt::EditRole));

    EXPECT_FALSE(stack.can_undo());
}

TEST_F(VariableCommandsTest, CancelUndoesThePendingEditsWhichStayRedoable) {
    check_a();
    set_b("new");

    model.cancel();

    EXPECT_EQ(value(ARow), "OFF");
    EXPECT_EQ(value(BRow), "old");
    EXPECT_FALSE(model.has_changes());
    EXPECT_FALSE(stack.can_undo());
    stack.redo();
    EXPECT_EQ(value(ARow), "ON");
}

TEST_F(VariableCommandsTest, CancelUndoesEveryEditEvenWhenTheValueIsBackToTheOriginal) {
    set_b("new");
    set_b("old");

    model.cancel();

    EXPECT_FALSE(stack.can_undo());
}

TEST_F(VariableCommandsTest, ConfigureRunsTheChangesAsACommand) {
    check_a();

    model.configure(runner());

    EXPECT_EQ(runs, (std::vector<Arguments>{{"-DA:BOOL=ON"}}));
    EXPECT_EQ(stack.undo_text(), "Configure");
}

TEST_F(VariableCommandsTest, ConfigureWithoutChangesPushesNothing) {
    model.configure(runner());

    EXPECT_TRUE(runs.empty());
    EXPECT_FALSE(stack.can_undo());
}

TEST_F(VariableCommandsTest, UndoOfConfigureReconfiguresWithTheOldValuesAndMakesTheChangesPendingAgain) {
    check_a();
    set_b("new");
    stack.undo();
    model.configure(runner());
    model.set_entries({CacheEntry{.name = "A", .type = "BOOL", .value = "ON"},
                       CacheEntry{.name = "B", .type = "STRING", .value = "old"}});  // the reload

    stack.undo();

    EXPECT_EQ(runs, (std::vector<Arguments>{{"-DA:BOOL=ON"}, {"-DA:BOOL=OFF"}}));
    EXPECT_EQ(value(ARow), "ON");
    EXPECT_TRUE(is_bold(ARow));
    EXPECT_FALSE(is_bold(BRow));
}

TEST_F(VariableCommandsTest, ChangesStayPendingAfterTheReloadOfTheUndoneConfigure) {
    check_a();
    model.configure(runner());
    stack.undo();

    model.set_entries({CacheEntry{.name = "A", .type = "BOOL", .value = "OFF"},
                       CacheEntry{.name = "B", .type = "STRING", .value = "old"}});

    EXPECT_EQ(value(ARow), "ON");
    EXPECT_TRUE(is_bold(ARow));
}

TEST_F(VariableCommandsTest, CancelAfterAnUndoneConfigureUndoesTheEditsBeforeIt) {
    check_a();
    model.configure(runner());
    stack.undo();

    model.cancel();

    EXPECT_EQ(value(ARow), "OFF");
    EXPECT_FALSE(model.has_changes());
    EXPECT_FALSE(stack.can_undo());
}

TEST_F(VariableCommandsTest, CancelAfterConfigureUndoesNothing) {
    check_a();
    model.configure(runner());

    model.cancel();

    EXPECT_EQ(stack.undo_text(), "Configure");
}

TEST_F(VariableCommandsTest, RedoOfConfigureRunsTheChangesAgain) {
    check_a();
    model.configure(runner());
    stack.undo();

    stack.redo();

    EXPECT_EQ(runs, (std::vector<Arguments>{{"-DA:BOOL=ON"}, {"-DA:BOOL=OFF"}, {"-DA:BOOL=ON"}}));
}
