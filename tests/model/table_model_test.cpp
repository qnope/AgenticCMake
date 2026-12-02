#include <string>
#include <utility>
#include <vector>

#include <QAbstractItemModel>
#include <QObject>
#include <QString>
#include <QVariant>
#include <gtest/gtest.h>

#include "model/table_model.h"

using namespace agentic_cmake::model;

namespace {

struct Person {
    std::string name;
    int age;
    std::string note;
};

using PersonTable = TableModel<Person, 2>;

PersonTable::Columns person_columns() {
    return {{
        {"Name", [](const Person& p) { return QVariant(QString::fromStdString(p.name)); }},
        {"Age", [](const Person& p) { return QVariant(p.age); }},
    }};
}

PersonTable::Roles person_roles() {
    return {{Qt::ToolTipRole, [](const Person& p) { return QVariant(QString::fromStdString(p.note)); }}};
}

std::vector<Person> three_people() {
    return {{"ann", 30, "first"}, {"bob", 40, "second"}, {"cid", 50, "third"}};
}

}  // namespace

TEST(TableModel, MovedRowsAreCountedAndNotCopied) {
    auto rows = three_people();
    const Person* buffer = rows.data();
    PersonTable model(std::move(rows), person_columns());
    EXPECT_EQ(model.rowCount(), 3);
    EXPECT_EQ(model.columnCount(), 2);
    EXPECT_EQ(&model.row(0), buffer);
}

TEST(TableModel, DisplayGivesColumnValueAndHeaderGivesTitle) {
    PersonTable model(three_people(), person_columns());
    EXPECT_EQ(model.data(model.index(1, 1), Qt::DisplayRole).toInt(), 40);
    EXPECT_EQ(model.data(model.index(1, 0), Qt::DisplayRole).toString(), QString("bob"));
    EXPECT_EQ(model.headerData(0, Qt::Horizontal, Qt::DisplayRole).toString(), QString("Name"));
}

TEST(TableModel, ExtraRoleGivesAccessorValueAndOtherRolesAreInvalid) {
    PersonTable model(three_people(), person_columns(), person_roles());
    EXPECT_EQ(model.data(model.index(2, 0), Qt::ToolTipRole).toString(), QString("third"));
    EXPECT_FALSE(model.data(model.index(2, 0), Qt::DecorationRole).isValid());
}

TEST(TableModel, FilterShowsMatchingRowsAndResetsOnce) {
    PersonTable model(three_people(), person_columns(), person_roles());
    int resets = 0;
    QObject::connect(&model, &QAbstractItemModel::modelReset, [&resets] { ++resets; });
    model.set_filter([](const Person& p) { return p.age > 45; });
    EXPECT_EQ(resets, 1);
    EXPECT_EQ(model.rowCount(), 1);
    EXPECT_EQ(model.data(model.index(0, 0), Qt::DisplayRole).toString(), QString("cid"));
    EXPECT_EQ(model.data(model.index(0, 0), Qt::ToolTipRole).toString(), QString("third"));
    EXPECT_EQ(model.headerData(1, Qt::Horizontal, Qt::DisplayRole).toString(), QString("Age"));
}

TEST(TableModel, SetRowsResetsOnceAndShowsNewRows) {
    PersonTable model(three_people(), person_columns());
    int resets = 0;
    QObject::connect(&model, &QAbstractItemModel::modelReset, [&resets] { ++resets; });
    std::vector<Person> rows{{"dan", 1, ""}, {"eve", 2, ""}};
    const Person* buffer = rows.data();
    model.set_rows(std::move(rows));
    EXPECT_EQ(resets, 1);
    EXPECT_EQ(model.rowCount(), 2);
    EXPECT_EQ(&model.row(0), buffer);
    EXPECT_EQ(model.data(model.index(1, 0), Qt::DisplayRole).toString(), QString("eve"));
}
