#include <memory>
#include <optional>
#include <string>

#include <gtest/gtest.h>

#include <QItemSelectionModel>

#include "gui/project_tree_panel.h"
#include "gui/target_details_panel.h"
#include "gui/target_edit_controls.h"
#include "gui/target_header.h"
#include "model/project.h"
#include "model/project_tree_model.h"
#include "model/target_details_model.h"
#include "tool/project_tools.h"

using namespace agentic_cmake;
using model::Directory;
using model::Project;
using model::SettingValue;
using model::Target;
using model::TargetDetailsModel;
using model::TargetSettings;
using model::TargetType;
using model::Visibility;

namespace {

// app links lib through its alias demo::lib; lib has effective settings, app only declared ones.
Project make_project() {
    return Project{{Directory{.source_path = ".", .targets = {"app", "lib"}}},
                   {Target{.name = "app", .type = TargetType::Executable, .directory = 0, .dependencies = {"lib"},
                           .definition_file = "CMakeLists.txt", .definition_line = 4,
                           .declared = TargetSettings{.links = {SettingValue{"demo::lib", Visibility::Private},
                                                                SettingValue{"m", Visibility::Private}}}},
                    Target{.name = "lib", .type = TargetType::StaticLibrary, .directory = 0,
                           .definition_file = "CMakeLists.txt", .definition_line = 2,
                           .declared = TargetSettings{.sources = {SettingValue{"lib.cpp", Visibility::Private}}},
                           .effective = TargetSettings{.sources = {SettingValue{"/src/lib.cpp", Visibility::None}}}}},
                   {{"demo::lib", "lib"}}};
}

// The shared selection model of a project tree, and the Target panel's link on it.
class TargetSelectionLinkTest : public testing::Test {
protected:
    TargetSelectionLinkTest() {
        icons_.setSourceModel(&tree_);
        link_.set_project(make_project());
    }

    void select(const QModelIndex& index) { selection_.setCurrentIndex(index, QItemSelectionModel::ClearAndSelect); }

    // The row of the details at this path of rows from the top.
    QModelIndex details_row(std::initializer_list<int> rows) const {
        QModelIndex index;
        for (const int row : rows) {
            index = link_.details()->index(row, 0, index);
        }
        return index;
    }

    model::ProjectTreeModel tree_{make_project(), "root"};
    gui::ProjectTreeIcons icons_;
    QItemSelectionModel selection_{&icons_};
    int shown_ = 0;
    gui::TargetSelectionLink link_{selection_, [this] { ++shown_; }};
};

}  // namespace

TEST_F(TargetSelectionLinkTest, NoCurrentIndexShowsNoTarget) {
    EXPECT_FALSE(link_.header().has_value());
    EXPECT_EQ(link_.details(), nullptr);
    EXPECT_EQ(gui::no_target_text(), QString("No target selected"));
}

TEST_F(TargetSelectionLinkTest, CurrentTargetNodeShowsItsHeaderAndDetails) {
    select(gui::target_index(icons_, "lib"));

    ASSERT_TRUE(link_.header().has_value());
    EXPECT_EQ(link_.header()->name, QString("lib"));
    EXPECT_EQ(link_.header()->definition, QString("CMakeLists.txt:2"));
    ASSERT_NE(link_.details(), nullptr);
    EXPECT_EQ(link_.details()->rowCount(), 2);
    EXPECT_EQ(details_row({1, 0, 0}).data().toString(), QString("/src/lib.cpp"));
    EXPECT_GE(shown_, 1);
}

TEST_F(TargetSelectionLinkTest, TargetWithoutEffectiveSettingsShowsOnlyDeclared) {
    select(gui::target_index(icons_, "app"));

    ASSERT_NE(link_.details(), nullptr);
    EXPECT_EQ(link_.details()->rowCount(), 1);
    EXPECT_EQ(details_row({0}).data().toString(), QString("Declared"));
}

TEST_F(TargetSelectionLinkTest, DirectoryNodeShowsNoTarget) {
    select(gui::target_index(icons_, "lib"));
    select(icons_.index(0, 0));

    EXPECT_FALSE(link_.header().has_value());
    EXPECT_EQ(link_.details(), nullptr);
}

TEST_F(TargetSelectionLinkTest, ActivatingALinkToAProjectTargetMakesItTheCurrentIndex) {
    select(gui::target_index(icons_, "app"));

    // Declared > Links > demo::lib, activated on its Visibility column.
    link_.activate(details_row({0, 0, 0}).siblingAtColumn(TargetDetailsModel::VisibilityColumn));

    EXPECT_EQ(selection_.currentIndex(), gui::target_index(icons_, "lib"));
    EXPECT_TRUE(selection_.isSelected(gui::target_index(icons_, "lib")));
    ASSERT_TRUE(link_.header().has_value());
    EXPECT_EQ(link_.header()->name, QString("lib"));
}

TEST_F(TargetSelectionLinkTest, ActivatingALinkToNoTargetKeepsTheCurrentIndex) {
    select(gui::target_index(icons_, "app"));

    link_.activate(details_row({0, 0, 1}));  // m

    EXPECT_EQ(selection_.currentIndex(), gui::target_index(icons_, "app"));
}

TEST_F(TargetSelectionLinkTest, LoadingAnotherProjectClearsTheSelectionAndThePanel) {
    select(gui::target_index(icons_, "lib"));

    link_.set_project(make_project());

    EXPECT_FALSE(selection_.currentIndex().isValid());
    EXPECT_FALSE(selection_.hasSelection());
    EXPECT_FALSE(link_.header().has_value());
    EXPECT_EQ(link_.details(), nullptr);
}

namespace {

model::PendingProject editable_pending() {
    auto app = make_project().targets()[0];
    app.editable = true;
    app.declared.compile_definitions = {
        SettingValue{.value = "A", .visibility = Visibility::Private},
        SettingValue{.value = "${DEFS}", .visibility = Visibility::Private,
                     .call = {.file = "CMakeLists.txt", .lock = model::CallLock::Written}}};
    auto lib = make_project().targets()[1];
    lib.editable = true;
    return {.project = Project{make_project().directories(), {app, lib}, make_project().aliases()}};
}

// Loads the editable project in tools that write nothing.
void load(tool::ProjectTools& tools, bool read_only = false) {
    tools.loaded({.kind = tool::LoadKind::Open, .project = editable_pending().project, .source_folder = "/demo",
                  .read_only = read_only});
}

// The Target panel's link on the tools of the editable project.
class EditableTargetLinkTest : public TargetSelectionLinkTest {
protected:
    EditableTargetLinkTest() {
        load(tools_);
        link_.set_tools(tools_);
        select(gui::target_index(icons_, "app"));
    }

    QModelIndex declared(const QString& value) const {
        return link_.details()->find([&](const model::DetailsNode& node) {
            return node.category && QString::fromStdString(node.text) == value;
        });
    }

    tool::ProjectTools tools_{{}};
};

}  // namespace

TEST_F(EditableTargetLinkTest, DetailsOnASessionAreEditable) {
    ASSERT_NE(link_.details(), nullptr);
    EXPECT_TRUE(link_.details()->flags(declared("A")).testFlag(Qt::ItemIsEditable));
    EXPECT_TRUE(link_.controls(false).add);
}

TEST_F(EditableTargetLinkTest, ReadOnlyLinkHasReadOnlyDetailsAndNoControl) {
    link_.set_read_only(true);

    ASSERT_NE(link_.details(), nullptr);
    EXPECT_FALSE(link_.details()->flags(declared("A")).testFlag(Qt::ItemIsEditable));
    EXPECT_EQ(link_.controls(true), gui::EditControls{});
}

TEST_F(EditableTargetLinkTest, RenameShowsTheTargetUnderItsNewName) {
    select(gui::target_index(icons_, "lib"));

    ASSERT_TRUE(link_.rename("core").has_value());

    ASSERT_TRUE(link_.header().has_value());
    EXPECT_EQ(link_.header()->name, QString("core"));
    ASSERT_NE(link_.details(), nullptr);
    EXPECT_TRUE(declared("lib.cpp").isValid());
    EXPECT_TRUE(link_.controls(false).apply);
}

TEST_F(EditableTargetLinkTest, RefusedRenameGivesItsErrorAndKeepsTheTarget) {
    const auto renamed = link_.rename("lib");

    ASSERT_FALSE(renamed.has_value());
    EXPECT_FALSE(renamed.error().empty());
    EXPECT_EQ(link_.header()->name, QString("app"));
    EXPECT_EQ(tools_.state().undo_text, "");
}

TEST_F(EditableTargetLinkTest, ChangeTypeShowsTheNewType) {
    ASSERT_TRUE(link_.change_type(model::TargetType::SharedLibrary).has_value());

    EXPECT_EQ(link_.header()->type, gui::type_text(model::TargetType::SharedLibrary));
}

TEST_F(EditableTargetLinkTest, AddingAnEmptyValueGivesItsEditableRow) {
    const auto row = link_.add_empty_value(model::SettingCategory::CompileOptions);

    ASSERT_TRUE(row.has_value());
    ASSERT_TRUE(row->isValid());
    EXPECT_EQ(row->data().toString(), QString());
    EXPECT_EQ(row->parent().data().toString(), QString("Compile options"));
    EXPECT_TRUE(row->flags().testFlag(Qt::ItemIsEditable));
}

TEST_F(EditableTargetLinkTest, AddingAnAliasAddsTheProposedAliasAndGivesItsEditableRow) {
    const auto row = link_.add_alias();

    ASSERT_TRUE(row.has_value());
    ASSERT_TRUE(row->isValid());
    EXPECT_EQ(row->data().toString(), QString("app_alias"));
    EXPECT_EQ(row->parent().data().toString(), QString("Aliases"));
    EXPECT_TRUE(row->flags().testFlag(Qt::ItemIsEditable));
    EXPECT_EQ(tools_.state().undo_text, "Add alias");
}

TEST_F(EditableTargetLinkTest, RemoveRemovesTheSelectedUnlockedValuesAsOneCommand) {
    ASSERT_TRUE(link_.remove({declared("A"), declared("${DEFS}")}).has_value());

    EXPECT_FALSE(declared("A").isValid());
    EXPECT_TRUE(declared("${DEFS}").isValid());
    EXPECT_EQ(tools_.state().undo_text, "Remove values");
    ASSERT_TRUE(tools_.undo().has_value());
    EXPECT_TRUE(declared("A").isValid());
}

TEST_F(EditableTargetLinkTest, AddingALinkAndCancellingGivesTheLoadedValuesBack) {
    ASSERT_TRUE(link_.add_link("lib").has_value());
    EXPECT_TRUE(declared("lib").isValid());

    link_.cancel();

    EXPECT_FALSE(declared("lib").isValid());
    EXPECT_FALSE(link_.controls(false).cancel);
}

TEST_F(EditableTargetLinkTest, AnEditOfTheDetailsIsUndoneByTheTools) {
    const auto row = link_.add_empty_value(model::SettingCategory::CompileOptions);
    ASSERT_TRUE(row.has_value());
    ASSERT_TRUE(link_.details()->setData(*row, QString("-O2")));
    ASSERT_TRUE(declared("-O2").isValid());
    EXPECT_EQ(tools_.state().undo_text, "Change value");

    ASSERT_TRUE(tools_.undo().has_value());

    EXPECT_FALSE(declared("-O2").isValid());
    EXPECT_TRUE(link_.details()->find([](const model::DetailsNode& node) {
                     return node.category == model::SettingCategory::CompileOptions && node.text.empty();
                 }).isValid());
    ASSERT_TRUE(tools_.undo().has_value());
    EXPECT_FALSE(link_.details()->find([](const model::DetailsNode& node) {
                      return node.category == model::SettingCategory::CompileOptions && node.text.empty();
                  }).isValid());
}

TEST_F(EditableTargetLinkTest, AnEditMadeThroughTheToolsShowsInTheDetailsAndTheHeader) {
    ASSERT_TRUE(tools_.add_value("app", model::SettingCategory::CompileOptions, "-Wall", Visibility::Private));
    ASSERT_TRUE(tools_.change_target_type("app", TargetType::SharedLibrary));

    EXPECT_TRUE(declared("-Wall").isValid());
    EXPECT_EQ(link_.header()->type, gui::type_text(TargetType::SharedLibrary));
    EXPECT_TRUE(link_.controls(false).apply);
}

// Opening a read-only project ends the session the link shows: the link leaves it, and shows no target.
TEST_F(EditableTargetLinkTest, OpeningAReadOnlyProjectShowsNoTarget) {
    ASSERT_TRUE(link_.header().has_value());

    load(tools_, true);

    EXPECT_FALSE(link_.target().has_value());
    EXPECT_FALSE(link_.header().has_value());
    EXPECT_EQ(link_.details(), nullptr);
    EXPECT_EQ(link_.session(), nullptr);
    EXPECT_FALSE(selection_.hasSelection());
}

// Real test 3: in a 1700 px window the Condition column took almost all the width and cut the values to 95 px.
TEST(TargetDetailsColumns, LongConditionsTakeAtMostAThirdOfTheView) {
    EXPECT_EQ(gui::condition_column_width(810, 650), 270);
}

TEST(TargetDetailsColumns, ShortConditionsTakeTheirWidth) {
    EXPECT_EQ(gui::condition_column_width(810, 120), 120);
}

// A view not shown yet has no width: the Condition column still gets a readable width.
TEST(TargetDetailsColumns, ViewWithNoWidthYetGivesAReadableWidth) {
    EXPECT_EQ(gui::condition_column_width(0, 650), 120);
}
