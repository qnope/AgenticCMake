#include <gtest/gtest.h>

#include <QAbstractItemModel>
#include <QCoreApplication>
#include <QFontMetrics>
#include <QCheckBox>
#include <QLineEdit>
#include <QTableView>

#include <string>
#include <vector>

#include "test_application.h"

import agentic_cmake.cmake.cmake_cache;
import agentic_cmake.gui.variables_panel;

using agentic_cmake::cmake::CacheEntry;
using agentic_cmake::gui::VariablesPanel;

namespace {

struct ApplicationEnvironment : testing::Environment {
    void SetUp() override { test_application(); }
};
[[maybe_unused]] testing::Environment* const application_environment =
    testing::AddGlobalTestEnvironment(new ApplicationEnvironment);

std::vector<CacheEntry> entries() {
    return {CacheEntry{.name = "CMAKE_BUILD_TYPE", .type = "STRING", .value = "Debug"},
            CacheEntry{.name = "CMAKE_COMMAND", .type = "INTERNAL", .value = "/usr/bin/cmake"},
            CacheEntry{.name = "CMAKE_CXX_COMPILER", .type = "FILEPATH", .value = "/usr/bin/c++",
                       .advanced = true},
            CacheEntry{.name = "CMAKE_CXX_FLAGS", .type = "STRING", .value = "-O2"}};
}

std::vector<std::string> shown_names(const VariablesPanel& panel) {
    const auto* model = panel.findChild<QTableView*>("table")->model();
    std::vector<std::string> names;
    for (int row = 0; row < model->rowCount(); ++row) {
        names.push_back(model->data(model->index(row, 0)).toString().toStdString());
    }
    return names;
}

void type_filter(VariablesPanel& panel, const QString& text) {
    panel.findChild<QLineEdit*>("filter")->setText(text);
}

QCheckBox& advanced_box(VariablesPanel& panel) { return *panel.findChild<QCheckBox*>("advanced"); }

using Names = std::vector<std::string>;

}  // namespace

TEST(VariablesPanel, FilterKeepsNamesContainingTheTextIgnoringCase) {
    VariablesPanel panel;
    panel.show_entries(entries());
    type_filter(panel, "build");
    EXPECT_EQ(shown_names(panel), Names{"CMAKE_BUILD_TYPE"});
    type_filter(panel, "BUILD");
    EXPECT_EQ(shown_names(panel), Names{"CMAKE_BUILD_TYPE"});
}

TEST(VariablesPanel, AdvancedEntriesAreHiddenUntilTheBoxIsChecked) {
    VariablesPanel panel;
    panel.show_entries(entries());
    EXPECT_FALSE(advanced_box(panel).isChecked());
    EXPECT_EQ(shown_names(panel), (Names{"CMAKE_BUILD_TYPE", "CMAKE_COMMAND", "CMAKE_CXX_FLAGS"}));
    advanced_box(panel).setChecked(true);
    EXPECT_EQ(shown_names(panel),
              (Names{"CMAKE_BUILD_TYPE", "CMAKE_COMMAND", "CMAKE_CXX_COMPILER", "CMAKE_CXX_FLAGS"}));
}

TEST(VariablesPanel, FilterAndAdvancedCombine) {
    VariablesPanel panel;
    panel.show_entries(entries());
    type_filter(panel, "cxx");
    EXPECT_EQ(shown_names(panel), Names{"CMAKE_CXX_FLAGS"});
    advanced_box(panel).setChecked(true);
    EXPECT_EQ(shown_names(panel), (Names{"CMAKE_CXX_COMPILER", "CMAKE_CXX_FLAGS"}));
}

TEST(VariablesPanel, NewEntriesReplaceTheOldRows) {
    VariablesPanel panel;
    panel.show_entries(entries());
    panel.show_entries({CacheEntry{.name = "FOO", .type = "BOOL", .value = "ON"}});
    EXPECT_EQ(shown_names(panel), Names{"FOO"});
}

TEST(VariablesPanel, NamesAreNotElidedAndValueTakesTheRemainingWidth) {
    VariablesPanel panel;
    panel.resize(900, 700);
    panel.show_entries({CacheEntry{.name = "CMAKE_CXX_COMPILER_LAUNCHER_WITH_A_VERY_LONG_NAME",
                                   .type = "FILEPATH",
                                   .value = "/Users/someone/a/rather/long/path/to/the/compiler"}});
    panel.show();
    QCoreApplication::processEvents();
    auto& table = *panel.findChild<QTableView*>("table");
    const QFontMetrics metrics(table.font());
    EXPECT_GE(table.columnWidth(0),
              metrics.horizontalAdvance("CMAKE_CXX_COMPILER_LAUNCHER_WITH_A_VERY_LONG_NAME"));
    EXPECT_GE(table.columnWidth(2), metrics.horizontalAdvance("FILEPATH"));
    EXPECT_GT(table.columnWidth(1), table.columnWidth(2));
}
