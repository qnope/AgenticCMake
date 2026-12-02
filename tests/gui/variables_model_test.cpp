#include <gtest/gtest.h>

#include <QModelIndex>
#include <QString>

#include <string>
#include <vector>

#include "test_application.h"

import agentic_cmake.cmake.cmake_cache;
import agentic_cmake.gui.variables_model;

using agentic_cmake::cmake::CacheEntry;
using agentic_cmake::gui::VariablesModel;

namespace {

std::vector<CacheEntry> entries() {
    return {CacheEntry{.name = "CMAKE_BUILD_TYPE", .type = "STRING", .value = "Debug",
                       .help = "Choose the type of build."},
            CacheEntry{.name = "CMAKE_COMMAND", .type = "INTERNAL", .value = "/usr/bin/cmake",
                       .help = "Path to CMake executable."}};
}

QString cell(const VariablesModel& model, int row, int column, int role = Qt::DisplayRole) {
    return model.data(model.index(row, column), role).toString();
}

}  // namespace

TEST(VariablesModel, HasNameValueTypeColumnsAndOneRowPerEntry) {
    const VariablesModel model{entries()};
    ASSERT_EQ(model.columnCount(), 3);
    EXPECT_EQ(model.headerData(0, Qt::Horizontal, Qt::DisplayRole).toString(), "Name");
    EXPECT_EQ(model.headerData(1, Qt::Horizontal, Qt::DisplayRole).toString(), "Value");
    EXPECT_EQ(model.headerData(2, Qt::Horizontal, Qt::DisplayRole).toString(), "Type");
    ASSERT_EQ(model.rowCount(), 2);
    EXPECT_EQ(cell(model, 0, 0), "CMAKE_BUILD_TYPE");
    EXPECT_EQ(cell(model, 0, 1), "Debug");
    EXPECT_EQ(cell(model, 0, 2), "STRING");
    EXPECT_EQ(cell(model, 1, 0), "CMAKE_COMMAND");
    EXPECT_EQ(cell(model, 1, 1), "/usr/bin/cmake");
    EXPECT_EQ(cell(model, 1, 2), "INTERNAL");
}

TEST(VariablesModel, TooltipOfEveryCellIsTheHelp) {
    const VariablesModel model{entries()};
    for (int column = 0; column < 3; ++column) {
        EXPECT_EQ(cell(model, 1, column, Qt::ToolTipRole), "Path to CMake executable.");
    }
}

TEST(VariablesModel, NoCellIsEditable) {
    const VariablesModel model{entries()};
    for (int row = 0; row < 2; ++row) {
        for (int column = 0; column < 3; ++column) {
            const auto flags = model.flags(model.index(row, column));
            EXPECT_FALSE(flags.testFlag(Qt::ItemIsEditable));
            EXPECT_TRUE(flags.testFlag(Qt::ItemIsEnabled));
        }
    }
}

TEST(VariablesModel, SettingNewEntriesReplacesTheRows) {
    VariablesModel model{entries()};
    model.set_entries({CacheEntry{.name = "FOO", .type = "BOOL", .value = "ON"}});
    ASSERT_EQ(model.rowCount(), 1);
    EXPECT_EQ(cell(model, 0, 0), "FOO");
}
