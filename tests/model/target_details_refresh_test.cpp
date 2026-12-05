#include <algorithm>
#include <utility>
#include <vector>

#include <QModelIndex>
#include <QObject>
#include <QPersistentModelIndex>
#include <gtest/gtest.h>

#include "model/command_stack.h"
#include "model/edit_commands.h"
#include "model/project_edits.h"
#include "model/target_details_model.h"
#include "target_details_test_helpers.h"

using namespace agentic_cmake::model;
using namespace agentic_cmake::model::target_details_test;

namespace {

// The row changes that a model notifies, recorded while the recorder lives.
struct RowSignals {
    explicit RowSignals(const TargetDetailsModel& model) {
        QObject::connect(&model, &QAbstractItemModel::rowsRemoved, &receiver,
                         [this](const QModelIndex& parent, int first, int last) {
                             removed.push_back({QPersistentModelIndex{parent}, first, last});
                         });
        QObject::connect(&model, &QAbstractItemModel::rowsInserted, &receiver,
                         [this](const QModelIndex& parent, int first, int last) {
                             inserted.push_back({QPersistentModelIndex{parent}, first, last});
                         });
        QObject::connect(&model, &QAbstractItemModel::modelReset, &receiver, [this] { ++resets; });
        QObject::connect(&model, &QAbstractItemModel::dataChanged, &receiver,
                         [this](const QModelIndex& top_left, const QModelIndex& bottom_right) {
                             changed.emplace_back(top_left, bottom_right);
                         });
    }

    struct Rows {
        QPersistentModelIndex parent;
        int first;
        int last;
    };

    // Whether a dataChanged covered the cell.
    bool covers(const QModelIndex& cell) const {
        return std::ranges::any_of(changed, [&](const auto& range) {
            const auto& [top_left, bottom_right] = range;
            return top_left.parent() == cell.parent() && top_left.row() <= cell.row() &&
                   cell.row() <= bottom_right.row() && top_left.column() <= cell.column() &&
                   cell.column() <= bottom_right.column();
        });
    }

    QObject receiver;
    std::vector<Rows> removed;
    std::vector<Rows> inserted;
    std::vector<std::pair<QPersistentModelIndex, QPersistentModelIndex>> changed;
    int resets = 0;
};

}  // namespace

TEST_F(EditableDetails, AnEditKeepsTheRowsInPlaceAndNotifiesTheChangedCells) {
    TargetDetailsModel model{session_, "app"};
    const QPersistentModelIndex core{declared_value(model, "core")};
    const QPersistentModelIndex declared{model.index(0, 0)};
    const RowSignals recorded{model};
    ASSERT_TRUE(model.setData(core.sibling(core.row(), VisibilityColumn), "PUBLIC"));
    ASSERT_TRUE(core.isValid());
    EXPECT_EQ(QModelIndex{core}, declared_value(model, "core"));
    EXPECT_EQ(core.sibling(core.row(), VisibilityColumn).data().toString(), "PUBLIC");
    EXPECT_TRUE(bold(model, core));
    EXPECT_TRUE(declared.isValid());
    EXPECT_TRUE(recorded.removed.empty());
    EXPECT_TRUE(recorded.inserted.empty());
    EXPECT_EQ(recorded.resets, 0);
    EXPECT_TRUE(recorded.covers(core));
    EXPECT_TRUE(recorded.covers(core.sibling(core.row(), VisibilityColumn)));
}

TEST_F(EditableDetails, AnEditThroughAnotherModelKeepsTheRowsInPlace) {
    TargetDetailsModel model{session_, "app"};
    TargetDetailsModel other{session_, "app"};
    const QPersistentModelIndex core{declared_value(model, "core")};
    const RowSignals recorded{model};
    ASSERT_TRUE(other.setData(declared_value(other, "core"), "base"));
    ASSERT_TRUE(core.isValid());
    EXPECT_EQ(core.data().toString(), "base");
    EXPECT_EQ(QModelIndex{core}, declared_value(model, "base"));
    EXPECT_TRUE(recorded.removed.empty());
    EXPECT_TRUE(recorded.covers(core));
}

TEST_F(EditableDetails, AnAddedValueInsertsOnlyItsRowAndItsUndoRemovesOnlyIt) {
    TargetDetailsModel model{session_, "app"};
    const QPersistentModelIndex core{declared_value(model, "core")};
    const QPersistentModelIndex defs{declared_value(model, "${DEFS}")};
    const RowSignals recorded{model};
    ASSERT_TRUE(session_.push_edit("Add", [](const PendingProject& pending) {
        return add_value(pending, "app", SettingCategory::Links, "extra", Visibility::Public);
    }));
    ASSERT_EQ(recorded.inserted.size(), 1U);
    EXPECT_EQ(QModelIndex{recorded.inserted[0].parent}, core.parent());
    EXPECT_EQ(recorded.inserted[0].first, 1);
    EXPECT_EQ(recorded.inserted[0].last, 1);
    EXPECT_TRUE(recorded.removed.empty());
    EXPECT_EQ(QModelIndex{core}, declared_value(model, "core"));
    EXPECT_EQ(QModelIndex{defs}, declared_value(model, "${DEFS}"));
    EXPECT_TRUE(bold(model, declared_value(model, "extra")));
    stack_.undo();
    ASSERT_EQ(recorded.removed.size(), 1U);
    EXPECT_EQ(QModelIndex{recorded.removed[0].parent}, core.parent());
    EXPECT_EQ(recorded.removed[0].first, 1);
    EXPECT_EQ(recorded.removed[0].last, 1);
    EXPECT_EQ(QModelIndex{core}, declared_value(model, "core"));
    EXPECT_FALSE(declared_value(model, "extra").isValid());
}

TEST_F(EditableDetails, AValueInANewCategoryInsertsOnlyTheCategoryRow) {
    TargetDetailsModel model{session_, "app"};
    const QPersistentModelIndex defs{declared_value(model, "${DEFS}")};
    const RowSignals recorded{model};
    ASSERT_TRUE(session_.push_edit("Add", [](const PendingProject& pending) {
        return add_value(pending, "app", SettingCategory::CompileOptions, "-O2", Visibility::Private);
    }));
    ASSERT_EQ(recorded.inserted.size(), 1U);
    EXPECT_EQ(QModelIndex{recorded.inserted[0].parent}, model.index(0, 0));
    EXPECT_EQ(recorded.inserted[0].first, 2);
    EXPECT_EQ(cell(model, 2, ValueColumn, model.index(0, 0)), "Compile options");
    EXPECT_EQ(cell(model, 0, ValueColumn, model.index(2, 0, model.index(0, 0))), "-O2");
    EXPECT_TRUE(recorded.removed.empty());
    EXPECT_EQ(QModelIndex{defs}, declared_value(model, "${DEFS}"));
}
