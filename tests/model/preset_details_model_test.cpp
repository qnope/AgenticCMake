#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <QModelIndex>
#include <QString>
#include <QStringList>
#include <gtest/gtest.h>

#include "model/preset_details_model.h"
#include "preset_details_test_helpers.h"

using namespace agentic_cmake::model;
using namespace agentic_cmake::model::preset_details_test;

TEST(PresetDetailsModel, ConfigurePresetHasTheCommonAndConfigureRows) {
    const Details details{{entry(PresetKind::Configure, "debug")}, PresetKind::Configure, "debug"};
    EXPECT_EQ(labels(details.model), common_rows_and({"generator", "binaryDir", "toolchainFile", "architecture",
                                                      "toolset", "cacheVariables"}));
}

TEST(PresetDetailsModel, BuildPresetHasTheCommonAndBuildRows) {
    const Details details{{entry(PresetKind::Build, "dev")}, PresetKind::Build, "dev"};
    EXPECT_EQ(labels(details.model),
              common_rows_and({"configurePreset", "configuration", "targets", "jobs", "cleanFirst"}));
}

TEST(PresetDetailsModel, TestPresetHasTheCommonAndTestRows) {
    const Details details{{entry(PresetKind::Test, "unit")}, PresetKind::Test, "unit"};
    EXPECT_EQ(labels(details.model),
              common_rows_and({"configurePreset", "configuration", "filter.include.name", "filter.exclude.name",
                               "output.outputOnFailure", "execution.jobs"}));
}

TEST(PresetDetailsModel, PackagePresetHasTheCommonAndPackageRows) {
    const Details details{{entry(PresetKind::Package, "zip")}, PresetKind::Package, "zip"};
    EXPECT_EQ(labels(details.model), common_rows_and({"configurePreset", "configurations", "generators"}));
}

TEST(PresetDetailsModel, WorkflowPresetHasNameDisplayNameAndOneRowPerStepInOrder) {
    const Json steps = Json::array({Json{{"type", "configure"}, {"name", "debug"}},
                                    Json{{"type", "build"}, {"name", "dev"}}, Json{{"type", "test"}, {"name", "unit"}}});
    const Details details{{entry(PresetKind::Workflow, "all", Json{{"steps", steps}})}, PresetKind::Workflow, "all"};
    EXPECT_EQ(labels(details.model),
              (std::vector<QString>{"name", "displayName", "configure: debug", "build: dev", "test: unit"}));
}

TEST(PresetDetailsModel, EnvironmentHasOneChildRowPerEntryWithTheInheritedOnes) {
    const Details details{{entry(PresetKind::Configure, "base", Json{{"environment", Json{{"CC", "gcc"}}}}),
                           entry(PresetKind::Configure, "debug",
                                 Json{{"inherits", "base"}, {"environment", Json{{"CXX", "g++"}}}})},
                          PresetKind::Configure, "debug"};
    const auto environment = value_of(details.model, "environment").siblingAtColumn(0);
    EXPECT_EQ(labels(details.model, environment), (std::vector<QString>{"CXX", "CC"}));
    EXPECT_EQ(text(details.model, value_of(details.model, "CC", environment)), "gcc");
}

// The Type cell of the row whose Field cell is `label`, under `parent`.
QString type_of(const PresetDetailsModel& model, const QString& label, const QModelIndex& parent) {
    return model.data(value_of(model, label, parent).siblingAtColumn(PresetDetailsModel::TypeColumn)).toString();
}

TEST(PresetDetailsModel, CacheVariableRowsShowTheNameTheValueTextAndTheType) {
    const Json variables{{"CMAKE_BUILD_TYPE", "Debug"},
                         {"BUILD_SHARED_LIBS", Json{{"type", "BOOL"}, {"value", "ON"}}},
                         {"X", true},
                         {"Y", false},
                         {"Z", nullptr}};
    const Details details{{entry(PresetKind::Configure, "debug", Json{{"cacheVariables", variables}})},
                          PresetKind::Configure, "debug"};
    const auto cache = value_of(details.model, "cacheVariables").siblingAtColumn(0);
    EXPECT_EQ(labels(details.model, cache),
              (std::vector<QString>{"CMAKE_BUILD_TYPE", "BUILD_SHARED_LIBS", "X", "Y", "Z"}));
    EXPECT_EQ(text(details.model, value_of(details.model, "CMAKE_BUILD_TYPE", cache)), "Debug");
    EXPECT_EQ(text(details.model, value_of(details.model, "BUILD_SHARED_LIBS", cache)), "ON");
    EXPECT_EQ(text(details.model, value_of(details.model, "X", cache)), "TRUE");
    EXPECT_EQ(text(details.model, value_of(details.model, "Y", cache)), "FALSE");
    EXPECT_EQ(text(details.model, value_of(details.model, "Z", cache)), "");
    EXPECT_EQ(type_of(details.model, "BUILD_SHARED_LIBS", cache), "BOOL");
    EXPECT_EQ(type_of(details.model, "CMAKE_BUILD_TYPE", cache), "");
    EXPECT_EQ(type_of(details.model, "X", cache), "");
}

TEST(PresetDetailsModel, ModelHasTheColumnsFieldValueAndType) {
    const Details details{build_presets(), PresetKind::Build, "dev"};
    EXPECT_EQ(details.model.columnCount(), 3);
    EXPECT_EQ(details.model.headerData(PresetDetailsModel::FieldColumn, Qt::Horizontal).toString(), "Field");
    EXPECT_EQ(details.model.headerData(PresetDetailsModel::ValueColumn, Qt::Horizontal).toString(), "Value");
    EXPECT_EQ(details.model.headerData(PresetDetailsModel::TypeColumn, Qt::Horizontal).toString(), "Type");
}

TEST(PresetDetailsModel, TypeColumnIsEmptyOnRowsThatAreNotCacheVariables) {
    const Json fields{{"binaryDir", "out"},
                      {"environment", Json{{"CC", "gcc"}}},
                      {"cacheVariables", Json{{"A", Json{{"type", "BOOL"}, {"value", "ON"}}}}}};
    const Details details{{entry(PresetKind::Configure, "debug", fields)}, PresetKind::Configure, "debug"};
    const auto type_cell = [&](const QModelIndex& value) {
        return details.model.data(value.siblingAtColumn(PresetDetailsModel::TypeColumn));
    };
    const auto environment = value_of(details.model, "environment").siblingAtColumn(0);
    EXPECT_FALSE(type_cell(value_of(details.model, "binaryDir")).isValid());
    EXPECT_FALSE(type_cell(value_of(details.model, "cacheVariables")).isValid());
    EXPECT_FALSE(type_cell(value_of(details.model, "CC", environment)).isValid());
}

TEST(PresetDetailsModel, InheritedCacheVariableComesAfterTheOwnOnesGreyOnItsThreeCellsWithItsOrigin) {
    const Json base_variables{{"A", Json{{"type", "BOOL"}, {"value", "ON"}}}};
    const Details details{
        {entry(PresetKind::Configure, "base", Json{{"cacheVariables", base_variables}}),
         entry(PresetKind::Configure, "debug", Json{{"inherits", "base"}, {"cacheVariables", Json{{"B", "1"}}}})},
        PresetKind::Configure, "debug"};
    const auto cache = value_of(details.model, "cacheVariables").siblingAtColumn(0);
    EXPECT_EQ(labels(details.model, cache), (std::vector<QString>{"B", "A"}));
    EXPECT_EQ(type_of(details.model, "A", cache), "BOOL");
    const auto inherited = value_of(details.model, "A", cache);
    for (const int column : {PresetDetailsModel::FieldColumn, PresetDetailsModel::ValueColumn,
                             PresetDetailsModel::TypeColumn}) {
        const auto cell = inherited.siblingAtColumn(column);
        EXPECT_TRUE(details.model.data(cell, Qt::ForegroundRole).toBool()) << column;
        EXPECT_TRUE(details.model.data(cell, Qt::ToolTipRole).toString().contains("base")) << column;
    }
    EXPECT_FALSE(details.model.data(value_of(details.model, "B", cache), Qt::ForegroundRole).toBool());
}

TEST(PresetDetailsModel, OwnValueIsShownNormally) {
    const Details details{build_presets(), PresetKind::Build, "base"};
    const auto jobs = value_of(details.model, "jobs");
    EXPECT_EQ(text(details.model, jobs), "4");
    EXPECT_FALSE(details.model.data(jobs, Qt::ForegroundRole).toBool());
    EXPECT_FALSE(details.model.data(jobs, Qt::ToolTipRole).isValid());
}

TEST(PresetDetailsModel, InheritedValueIsGreyWithItsOriginInTheTooltip) {
    const Details details{build_presets(), PresetKind::Build, "dev"};
    const auto jobs = value_of(details.model, "jobs");
    EXPECT_EQ(text(details.model, jobs), "4");
    EXPECT_TRUE(details.model.data(jobs, Qt::ForegroundRole).toBool());
    EXPECT_TRUE(details.model.data(jobs.siblingAtColumn(0), Qt::ForegroundRole).toBool());
    EXPECT_TRUE(details.model.data(jobs, Qt::ToolTipRole).toString().contains("base"));
}

TEST(PresetDetailsModel, InheritedNestedValueIsGrey) {
    const Details details{{entry(PresetKind::Test, "base", Json{{"output", Json{{"outputOnFailure", true}}}}),
                           entry(PresetKind::Test, "unit", Json{{"inherits", "base"}})},
                          PresetKind::Test, "unit"};
    const auto output = value_of(details.model, "output.outputOnFailure");
    EXPECT_EQ(details.model.data(output, Qt::CheckStateRole).toInt(), Qt::Checked);
    EXPECT_TRUE(details.model.data(output, Qt::ForegroundRole).toBool());
}

TEST(PresetDetailsModel, BooleanFieldsAreCheckboxes) {
    const Details details{{entry(PresetKind::Build, "dev", Json{{"hidden", true}, {"cleanFirst", false}})},
                          PresetKind::Build, "dev"};
    const auto hidden = value_of(details.model, "hidden");
    const auto clean_first = value_of(details.model, "cleanFirst");
    EXPECT_EQ(details.model.data(hidden, Qt::CheckStateRole).toInt(), Qt::Checked);
    EXPECT_EQ(details.model.data(clean_first, Qt::CheckStateRole).toInt(), Qt::Unchecked);
    EXPECT_TRUE(details.model.flags(hidden).testFlag(Qt::ItemIsUserCheckable));
    EXPECT_FALSE(details.model.flags(hidden).testFlag(Qt::ItemIsEditable));
    EXPECT_FALSE(details.model.data(value_of(details.model, "jobs"), Qt::CheckStateRole).isValid());
}

TEST(PresetDetailsModel, ListsAreShownSeparatedBySemicolons) {
    const Details details{build_presets(), PresetKind::Build, "dev"};
    EXPECT_EQ(text(details.model, value_of(details.model, "targets")), "app;lib");
    EXPECT_EQ(details.model.data(value_of(details.model, "targets"), Qt::EditRole).toString(), "app;lib");
    EXPECT_EQ(text(details.model, value_of(details.model, "inherits")), "base");
}

TEST(PresetDetailsModel, ConfigurePresetGivesTheConfigurePresetsAsChoices) {
    const Details details{build_presets(), PresetKind::Build, "dev"};
    const auto configure_preset = value_of(details.model, "configurePreset");
    EXPECT_EQ(details.model.data(configure_preset, PresetDetailsModel::ChoicesRole).toStringList(),
              (QStringList{"debug", "release"}));
    EXPECT_FALSE(details.model.data(value_of(details.model, "jobs"), PresetDetailsModel::ChoicesRole).isValid());
}
