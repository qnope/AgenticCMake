#include <gtest/gtest.h>

#include <QModelIndex>
#include <QString>

#include <vector>

import agentic_cmake.cmake.cmake_cache;
import agentic_cmake.model.variables_model;

using agentic_cmake::cmake::CacheEntry;
using agentic_cmake::model::VariablesModel;

namespace {

std::vector<CacheEntry> entries() {
    return {CacheEntry{.name = "CMAKE_BUILD_TYPE", .type = "STRING", .value = "Debug",
                       .help = "Choose the type of build."},
            CacheEntry{.name = "CMAKE_COMMAND", .type = "INTERNAL", .value = "/usr/bin/cmake",
                       .help = "Path to CMake executable."},
            CacheEntry{.name = "CMAKE_BUILD_TOOL", .type = "FILEPATH", .value = "/usr/bin/ninja",
                       .help = "Build tool.", .advanced = true}};
}

QString cell(const VariablesModel& model, int row, int column, int role = Qt::DisplayRole) {
    return model.data(model.index(row, column), role).toString();
}

}  // namespace

TEST(VariablesModel, HidesAdvancedEntriesAndHasNameValueTypeHeaders) {
    const VariablesModel model{entries()};
    EXPECT_EQ(model.rowCount(), 2);
    ASSERT_EQ(model.columnCount(), 3);
    EXPECT_EQ(model.headerData(0, Qt::Horizontal).toString(), "Name");
    EXPECT_EQ(model.headerData(1, Qt::Horizontal).toString(), "Value");
    EXPECT_EQ(model.headerData(2, Qt::Horizontal).toString(), "Type");
}

TEST(VariablesModel, ShowsEachColumnAndTheHelpAsTooltip) {
    const VariablesModel model{entries()};
    EXPECT_EQ(cell(model, 1, 0), "CMAKE_COMMAND");
    EXPECT_EQ(cell(model, 1, 1), "/usr/bin/cmake");
    EXPECT_EQ(cell(model, 1, 2), "INTERNAL");
    for (int column = 0; column < 3; ++column) {
        EXPECT_EQ(cell(model, 1, column, Qt::ToolTipRole), "Path to CMake executable.");
    }
}

TEST(VariablesModel, FiltersByNameIgnoringCaseAndShowsAdvancedWhenAsked) {
    VariablesModel model{entries()};
    model.set_name_filter("cmake_b");
    ASSERT_EQ(model.rowCount(), 1);
    EXPECT_EQ(cell(model, 0, 0), "CMAKE_BUILD_TYPE");
    model.set_show_advanced(true);
    ASSERT_EQ(model.rowCount(), 2);
    EXPECT_EQ(cell(model, 1, 0), "CMAKE_BUILD_TOOL");
    model.set_show_advanced(false);
    EXPECT_EQ(model.rowCount(), 1);
}

TEST(VariablesModel, SettingNewEntriesReplacesTheRows) {
    VariablesModel model{entries()};
    model.set_entries({CacheEntry{.name = "FOO", .type = "BOOL", .value = "ON"}});
    ASSERT_EQ(model.rowCount(), 1);
    EXPECT_EQ(cell(model, 0, 0), "FOO");
}
