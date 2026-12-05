#include <string>
#include <utility>
#include <vector>

#include <QModelIndex>
#include <QString>
#include <QStringList>
#include <gtest/gtest.h>

#include "cmake/cmake_cache.h"
#include "model/variables_model.h"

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

constexpr int NameColumn = 0;
constexpr int ValueColumn = 1;
constexpr int TypeColumn = 2;

// The rows, in this order: CMAKE_BUILD_TYPE, CMAKE_COMMAND, ENABLE_TESTS, OUTPUT_DIR.
std::vector<CacheEntry> editable_entries() {
    return {CacheEntry{.name = "CMAKE_BUILD_TYPE", .type = "STRING", .value = "Debug",
                       .strings = {"Debug", "Release", "MinSizeRel"}},
            CacheEntry{.name = "CMAKE_COMMAND", .type = "INTERNAL", .value = "/usr/bin/cmake"},
            CacheEntry{.name = "ENABLE_TESTS", .type = "BOOL", .value = "OFF"},
            CacheEntry{.name = "OUTPUT_DIR", .type = "PATH", .value = "/out"}};
}

constexpr int BuildTypeRow = 0;
constexpr int CommandRow = 1;
constexpr int BoolRow = 2;
constexpr int PathRow = 3;

QModelIndex value_cell(const VariablesModel& model, int row) { return model.index(row, ValueColumn); }

Qt::CheckState check_state(const VariablesModel& model, int row) {
    return static_cast<Qt::CheckState>(model.data(value_cell(model, row), Qt::CheckStateRole).toInt());
}

bool set_check(VariablesModel& model, int row, Qt::CheckState state) {
    return model.setData(value_cell(model, row), static_cast<int>(state), Qt::CheckStateRole);
}

bool set_text(VariablesModel& model, int row, const QString& text) {
    return model.setData(value_cell(model, row), text, Qt::EditRole);
}

bool is_bold(const VariablesModel& model, int row, int column) {
    return model.data(model.index(row, column), Qt::FontRole).toBool();
}

using Edits = std::vector<std::pair<std::string, std::string>>;

// Records the edits that a model forwards to its callback.
Edits& record_edits(VariablesModel& model, Edits& edits) {
    model.set_edit_function(
        [&edits](const std::string& name, const std::string& value) { edits.emplace_back(name, value); });
    return edits;
}

CacheEntry pending(std::string name, std::string value) {
    return CacheEntry{.name = std::move(name), .value = std::move(value)};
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

TEST(VariablesModel, BoolValueIsCheckableNotEditable) {
    const VariablesModel model{editable_entries()};
    const auto flags = model.flags(value_cell(model, BoolRow));
    EXPECT_TRUE(flags.testFlag(Qt::ItemIsUserCheckable));
    EXPECT_FALSE(flags.testFlag(Qt::ItemIsEditable));
    EXPECT_TRUE(flags.testFlag(Qt::ItemIsEnabled));
}

TEST(VariablesModel, BoolCheckStateFollowsCMakeTruth) {
    for (const auto* value : {"ON", "true", "Yes", "Y", "1", "on", "TRUE"}) {
        const VariablesModel model{{CacheEntry{.name = "B", .type = "BOOL", .value = value}}};
        EXPECT_EQ(check_state(model, 0), Qt::Checked) << value;
    }
    for (const auto* value : {"OFF", "0", "NO", "", "other", "FALSE", "N"}) {
        const VariablesModel model{{CacheEntry{.name = "B", .type = "BOOL", .value = value}}};
        EXPECT_EQ(check_state(model, 0), Qt::Unchecked) << value;
    }
}

TEST(VariablesModel, CheckingABoolForwardsOnAndOffAndChangesNoRow) {
    VariablesModel model{editable_entries()};
    Edits edits;
    record_edits(model, edits);
    EXPECT_TRUE(set_check(model, BoolRow, Qt::Checked));
    EXPECT_EQ(edits, (Edits{{"ENABLE_TESTS", "ON"}}));
    EXPECT_EQ(cell(model, BoolRow, ValueColumn), "OFF");
    model.set_pending({pending("ENABLE_TESTS", "ON")});
    EXPECT_EQ(cell(model, BoolRow, ValueColumn), "ON");
    EXPECT_EQ(check_state(model, BoolRow), Qt::Checked);
    EXPECT_TRUE(set_check(model, BoolRow, Qt::Unchecked));
    EXPECT_EQ(edits, (Edits{{"ENABLE_TESTS", "ON"}, {"ENABLE_TESTS", "OFF"}}));
    EXPECT_EQ(check_state(model, BoolRow), Qt::Checked);
}

TEST(VariablesModel, TextValueIsEditableAndSetDataForwardsIt) {
    VariablesModel model{editable_entries()};
    Edits edits;
    record_edits(model, edits);
    const auto flags = model.flags(value_cell(model, PathRow));
    EXPECT_TRUE(flags.testFlag(Qt::ItemIsEditable));
    EXPECT_FALSE(flags.testFlag(Qt::ItemIsUserCheckable));
    EXPECT_EQ(cell(model, PathRow, ValueColumn, Qt::EditRole), "/out");
    EXPECT_FALSE(model.data(value_cell(model, PathRow), Qt::CheckStateRole).isValid());
    EXPECT_TRUE(set_text(model, PathRow, "/new out"));
    EXPECT_EQ(edits, (Edits{{"OUTPUT_DIR", "/new out"}}));
    EXPECT_EQ(cell(model, PathRow, ValueColumn), "/out");
    model.set_pending({pending("OUTPUT_DIR", "/new out")});
    EXPECT_EQ(cell(model, PathRow, ValueColumn), "/new out");
    EXPECT_EQ(cell(model, PathRow, ValueColumn, Qt::EditRole), "/new out");
}

TEST(VariablesModel, SettingTheShownValueForwardsNothing) {
    VariablesModel model{editable_entries()};
    Edits edits;
    record_edits(model, edits);
    EXPECT_TRUE(set_text(model, PathRow, "/out"));
    EXPECT_TRUE(set_check(model, BoolRow, Qt::Unchecked));
    EXPECT_TRUE(edits.empty());
}

TEST(VariablesModel, NameTypeAndInternalEntriesAreNotEditable) {
    VariablesModel model{editable_entries()};
    Edits edits;
    record_edits(model, edits);
    constexpr auto Editing = Qt::ItemIsEditable | Qt::ItemIsUserCheckable;
    for (int row = 0; row < model.rowCount(); ++row) {
        for (const int column : {NameColumn, TypeColumn}) {
            EXPECT_FALSE(model.flags(model.index(row, column)) & Editing) << row << ',' << column;
            EXPECT_FALSE(model.setData(model.index(row, column), "x", Qt::EditRole));
        }
    }
    EXPECT_FALSE(model.flags(value_cell(model, CommandRow)) & Editing);
    EXPECT_FALSE(set_text(model, CommandRow, "/other/cmake"));
    EXPECT_FALSE(set_text(model, BoolRow, "ON"));
    EXPECT_FALSE(set_check(model, PathRow, Qt::Checked));
    EXPECT_TRUE(edits.empty());
    EXPECT_FALSE(model.has_pending());
}

TEST(VariablesModel, PendingRowIsBoldAndShowsItsPendingValue) {
    VariablesModel model{editable_entries()};
    EXPECT_FALSE(model.has_pending());
    EXPECT_FALSE(is_bold(model, PathRow, ValueColumn));
    model.set_pending({pending("ENABLE_TESTS", "ON"), pending("OUTPUT_DIR", "/new")});
    for (const int column : {NameColumn, ValueColumn, TypeColumn}) {
        EXPECT_TRUE(is_bold(model, PathRow, column));
        EXPECT_TRUE(is_bold(model, BoolRow, column));
        EXPECT_FALSE(is_bold(model, BuildTypeRow, column));
    }
    EXPECT_TRUE(model.has_pending());
    EXPECT_EQ(cell(model, PathRow, ValueColumn), "/new");
    EXPECT_EQ(cell(model, BoolRow, ValueColumn), "ON");
    EXPECT_EQ(cell(model, PathRow, TypeColumn), "PATH");
}

TEST(VariablesModel, ARowGivenAsPendingIsBoldEvenWithItsLoadedValue) {
    VariablesModel model{editable_entries()};
    model.set_pending({pending("OUTPUT_DIR", "/out")});
    EXPECT_TRUE(is_bold(model, PathRow, ValueColumn));
}

TEST(VariablesModel, NoPendingValueShowsTheLoadedValuesAgain) {
    VariablesModel model{editable_entries()};
    model.set_pending({pending("OUTPUT_DIR", "/new"), pending("CMAKE_BUILD_TYPE", "Release"),
                       pending("ENABLE_TESTS", "ON")});
    model.set_pending({});
    EXPECT_EQ(cell(model, PathRow, ValueColumn), "/out");
    EXPECT_EQ(cell(model, BuildTypeRow, ValueColumn), "Debug");
    EXPECT_EQ(cell(model, BoolRow, ValueColumn), "OFF");
    EXPECT_FALSE(is_bold(model, PathRow, ValueColumn));
    EXPECT_FALSE(model.has_pending());
}

TEST(VariablesModel, NewEntriesHaveNoPendingValue) {
    VariablesModel model{editable_entries()};
    model.set_pending({pending("OUTPUT_DIR", "/new")});
    auto entries = editable_entries();
    entries[PathRow].value = "/loaded";
    model.set_entries(std::move(entries));
    EXPECT_EQ(cell(model, PathRow, ValueColumn), "/loaded");
    EXPECT_FALSE(is_bold(model, PathRow, ValueColumn));
    EXPECT_FALSE(model.has_pending());
}

TEST(VariablesModel, ChoicesRoleGivesTheStrings) {
    const VariablesModel model{editable_entries()};
    EXPECT_EQ(VariablesModel::ChoicesRole, Qt::UserRole);
    EXPECT_EQ(model.data(value_cell(model, BuildTypeRow), VariablesModel::ChoicesRole).toStringList(),
              (QStringList{"Debug", "Release", "MinSizeRel"}));
    EXPECT_TRUE(model.data(value_cell(model, PathRow), VariablesModel::ChoicesRole).toStringList().isEmpty());
}

TEST(VariablesModel, EditsAndPendingValuesKeepWorkingWithAFilter) {
    VariablesModel model{editable_entries()};
    Edits edits;
    record_edits(model, edits);
    model.set_name_filter("output");
    ASSERT_EQ(model.rowCount(), 1);
    EXPECT_TRUE(set_text(model, 0, "/filtered"));
    EXPECT_EQ(edits, (Edits{{"OUTPUT_DIR", "/filtered"}}));
    model.set_pending({pending("OUTPUT_DIR", "/filtered"), pending("CMAKE_BUILD_TYPE", "Release")});
    EXPECT_TRUE(is_bold(model, 0, ValueColumn));
    EXPECT_EQ(cell(model, 0, ValueColumn), "/filtered");
    model.set_name_filter("");
    EXPECT_EQ(cell(model, PathRow, ValueColumn), "/filtered");
    EXPECT_EQ(cell(model, BuildTypeRow, ValueColumn), "Release");
    EXPECT_TRUE(is_bold(model, BuildTypeRow, ValueColumn));
}

TEST(VariablesModel, ReadOnlyCellsAreNeitherCheckableNorEditable) {
    VariablesModel model{editable_entries()};
    model.set_read_only(true);
    EXPECT_TRUE(model.is_read_only());
    constexpr auto Editing = Qt::ItemIsEditable | Qt::ItemIsUserCheckable;
    for (int row = 0; row < model.rowCount(); ++row) {
        for (const int column : {NameColumn, ValueColumn, TypeColumn}) {
            EXPECT_FALSE(model.flags(model.index(row, column)) & Editing) << row << ',' << column;
        }
    }
    EXPECT_TRUE(model.flags(value_cell(model, BoolRow)).testFlag(Qt::ItemIsEnabled));
}

TEST(VariablesModel, ReadOnlyRefusesSetDataAndForwardsNothing) {
    VariablesModel model{editable_entries()};
    Edits edits;
    record_edits(model, edits);
    model.set_read_only(true);
    EXPECT_FALSE(set_check(model, BoolRow, Qt::Checked));
    EXPECT_FALSE(set_text(model, PathRow, "/new"));
    EXPECT_FALSE(set_text(model, BuildTypeRow, "Release"));
    EXPECT_TRUE(edits.empty());
}

TEST(VariablesModel, SetBackToEditableCellsBehaveAsBefore) {
    VariablesModel model{editable_entries()};
    Edits edits;
    record_edits(model, edits);
    model.set_read_only(true);
    model.set_read_only(false);
    EXPECT_FALSE(model.is_read_only());
    EXPECT_TRUE(model.flags(value_cell(model, BoolRow)).testFlag(Qt::ItemIsUserCheckable));
    EXPECT_TRUE(model.flags(value_cell(model, PathRow)).testFlag(Qt::ItemIsEditable));
    EXPECT_TRUE(set_check(model, BoolRow, Qt::Checked));
    EXPECT_TRUE(set_text(model, PathRow, "/new"));
    EXPECT_EQ(edits, (Edits{{"ENABLE_TESTS", "ON"}, {"OUTPUT_DIR", "/new"}}));
}
