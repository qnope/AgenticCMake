#include <string>
#include <utility>
#include <vector>

#include <QModelIndex>
#include <QString>
#include <QVariant>
#include <gtest/gtest.h>

#include "model/pending_project.h"
#include "model/project.h"
#include "model/target_details_model.h"

using namespace agentic_cmake::model;

namespace {

constexpr int ValueColumn = TargetDetailsModel::ValueColumn;
constexpr int VisibilityColumn = TargetDetailsModel::VisibilityColumn;

QString cell(const TargetDetailsModel& model, int row, int column, const QModelIndex& parent) {
    return model.data(model.index(row, column, parent), Qt::DisplayRole).toString();
}

std::vector<QString> child_texts(const TargetDetailsModel& model, const QModelIndex& parent) {
    std::vector<QString> texts;
    for (int row = 0; row < model.rowCount(parent); ++row) {
        texts.push_back(cell(model, row, ValueColumn, parent));
    }
    return texts;
}

// The row of the category titled `title` in the section at `section`.
QModelIndex category(const TargetDetailsModel& model, int section, const QString& title) {
    const auto parent = model.index(section, 0);
    for (int row = 0; row < model.rowCount(parent); ++row) {
        if (cell(model, row, ValueColumn, parent) == title) {
            return model.index(row, ValueColumn, parent);
        }
    }
    return {};
}

SettingValue header(std::string value, Visibility visibility, CallLock lock = CallLock::None) {
    return {.value = std::move(value), .visibility = visibility, .call = {.file = "CMakeLists.txt", .line = 3, .lock = lock}};
}

// `core` (editable) has a compile option, the headers `<vector>` PUBLIC and `pch.h` PRIVATE.
Target core_target() {
    Target core{.name = "core", .type = TargetType::StaticLibrary, .definition_file = "CMakeLists.txt", .editable = true};
    core.declared.compile_options = {header("-Wall", Visibility::Private)};
    core.declared.precompile_headers = {header("<vector>", Visibility::Public), header("pch.h", Visibility::Private)};
    return core;
}

// `app` (editable) reuses the precompiled headers of `core`.
Target app_target() {
    Target app{.name = "app", .type = TargetType::Executable, .definition_file = "CMakeLists.txt", .editable = true};
    app.declared.compile_options = {header("-Wall", Visibility::Private)};
    app.declared.precompile_reuse = {header("core", Visibility::None)};
    return app;
}

Project project_with(Target core, Target app = app_target()) {
    return Project{{Directory{.source_path = ".", .targets = {"app", "core"}}}, {std::move(app), std::move(core)}};
}

QModelIndex headers_of(const TargetDetailsModel& model) { return category(model, 0, "Precompiled headers"); }

}  // namespace

TEST(TargetDetailsPrecompile, TheCategoryFollowsCompileOptionsAndListsTheHeadersInOrder) {
    const TargetDetailsModel model{project_with(core_target()), "core"};
    EXPECT_EQ(child_texts(model, model.index(0, 0)),
              (std::vector<QString>{"Compile options", "Precompiled headers"}));
    const auto headers = headers_of(model);
    EXPECT_EQ(child_texts(model, headers), (std::vector<QString>{"<vector>", "pch.h"}));
    EXPECT_EQ(cell(model, 0, VisibilityColumn, headers), "PUBLIC");
    EXPECT_EQ(cell(model, 1, VisibilityColumn, headers), "PRIVATE");
}

TEST(TargetDetailsPrecompile, AnUnlockedHeaderIsEditedThroughSetData) {
    const auto project = project_with(core_target());
    std::vector<ValueEdit> edits;
    TargetDetailsModel model{PendingProject{.project = project}, project, "core",
                             [&](const std::string&, const ValueEdit& edit) {
                                 edits.push_back(edit);
                                 return true;
                             }};
    const auto pch = model.index(1, ValueColumn, headers_of(model));
    EXPECT_TRUE(model.flags(pch).testFlag(Qt::ItemIsEditable));
    EXPECT_TRUE(model.flags(pch.siblingAtColumn(VisibilityColumn)).testFlag(Qt::ItemIsEditable));
    EXPECT_TRUE(model.setData(pch, "core_pch.h"));
    EXPECT_TRUE(model.setData(pch.siblingAtColumn(VisibilityColumn), "PUBLIC"));
    const std::vector<ValueEdit> expected{
        {.target = "core", .category = SettingCategory::PrecompileHeaders, .index = 1,
         .change = std::string{"core_pch.h"}},
        {.target = "core", .category = SettingCategory::PrecompileHeaders, .index = 1, .change = Visibility::Public}};
    EXPECT_EQ(edits, expected);
}

TEST(TargetDetailsPrecompile, ALockedHeaderIsNotEditableAndGivesTheReasonOfItsLock) {
    auto core = core_target();
    core.declared.precompile_headers[0].call.lock = CallLock::Block;
    const auto project = project_with(std::move(core));
    TargetDetailsModel model{PendingProject{.project = project}, project, "core",
                             [](const std::string&, const ValueEdit&) { return true; }};
    const auto vector = model.index(0, ValueColumn, headers_of(model));
    EXPECT_FALSE(model.flags(vector).testFlag(Qt::ItemIsEditable));
    EXPECT_FALSE(model.flags(vector.siblingAtColumn(VisibilityColumn)).testFlag(Qt::ItemIsEditable));
    EXPECT_EQ(model.data(vector, Qt::ToolTipRole).toString(), "Written under a condition or in a function");
}

TEST(TargetDetailsPrecompile, AReuseGivesARowReuseFromTheReusedTargetThatIsNotEditable) {
    const auto project = project_with(core_target());
    bool edited = false;
    TargetDetailsModel model{PendingProject{.project = project}, project, "app",
                             [&](const std::string&, const ValueEdit&) {
                                 edited = true;
                                 return true;
                             }};
    const auto headers = headers_of(model);
    ASSERT_EQ(model.rowCount(headers), 1);
    const auto reuse = model.index(0, ValueColumn, headers);
    EXPECT_EQ(model.data(reuse).toString(), "Reuse from core");
    EXPECT_EQ(model.data(reuse, TargetDetailsModel::TargetRole).toString(), "core");
    EXPECT_TRUE(cell(model, 0, VisibilityColumn, headers).isEmpty());
    EXPECT_EQ(model.node(reuse).member, &TargetSettings::precompile_reuse);
    EXPECT_FALSE(model.flags(reuse).testFlag(Qt::ItemIsEditable));
    EXPECT_FALSE(model.flags(reuse.siblingAtColumn(VisibilityColumn)).testFlag(Qt::ItemIsEditable));
    EXPECT_FALSE(model.setData(reuse, "other"));
    EXPECT_FALSE(edited);
}

TEST(TargetDetailsPrecompile, TheReuseRowFollowsTheHeaders) {
    auto app = app_target();
    app.declared.precompile_headers = {header("app.h", Visibility::Private)};
    const TargetDetailsModel model{project_with(core_target(), std::move(app)), "app"};
    const auto headers = headers_of(model);
    EXPECT_EQ(child_texts(model, headers), (std::vector<QString>{"app.h", "Reuse from core"}));
    EXPECT_EQ(model.node(model.index(0, ValueColumn, headers)).member, &TargetSettings::precompile_headers);
}

TEST(TargetDetailsPrecompile, EffectiveHeadersAreShownInTheEffectiveSection) {
    auto core = core_target();
    core.effective = TargetSettings{.precompile_headers = {{"<vector>", Visibility::None}, {"pch.h", Visibility::None}}};
    const TargetDetailsModel model{project_with(std::move(core)), "core"};
    EXPECT_EQ(cell(model, 1, ValueColumn, {}), "Effective");
    const auto effective = category(model, 1, "Precompiled headers");
    EXPECT_EQ(child_texts(model, effective), (std::vector<QString>{"<vector>", "pch.h"}));
    EXPECT_FALSE(model.node(model.index(0, ValueColumn, effective)).category.has_value());
}

TEST(TargetDetailsPrecompile, APendingChangedHeaderOrReuseIsBold) {
    const auto loaded = project_with(core_target());
    auto core = core_target();
    core.declared.precompile_headers[1].value = "core_pch.h";
    auto app = app_target();
    app.declared.precompile_reuse[0].value = "base";
    const PendingProject pending{.project = project_with(std::move(core), std::move(app)),
                                 .changed_targets = {"app", "core"}};
    const auto accept = [](const std::string&, const ValueEdit&) { return true; };
    const TargetDetailsModel core_model{pending, loaded, "core", accept};
    const auto headers = headers_of(core_model);
    EXPECT_FALSE(core_model.data(core_model.index(0, ValueColumn, headers), Qt::FontRole).toBool());
    EXPECT_TRUE(core_model.data(core_model.index(1, ValueColumn, headers), Qt::FontRole).toBool());
    const TargetDetailsModel app_model{pending, loaded, "app", accept};
    EXPECT_TRUE(app_model.data(app_model.index(0, ValueColumn, headers_of(app_model)), Qt::FontRole).toBool());
}

TEST(TargetDetailsPrecompile, ANewPendingReuseUpdatesTheRowInPlace) {
    const auto loaded = project_with(core_target());
    TargetDetailsModel model{PendingProject{.project = loaded}, loaded, "app",
                             [](const std::string&, const ValueEdit&) { return true; }};
    auto app = app_target();
    app.declared.precompile_headers = {header("app.h", Visibility::Private)};
    app.declared.precompile_reuse.clear();
    model.set_pending(PendingProject{.project = project_with(core_target(), std::move(app)), .changed_targets = {"app"}},
                      loaded);
    const auto headers = headers_of(model);
    EXPECT_EQ(child_texts(model, headers), std::vector<QString>{"app.h"});
    EXPECT_EQ(model.node(model.index(0, ValueColumn, headers)).member, &TargetSettings::precompile_headers);
}
