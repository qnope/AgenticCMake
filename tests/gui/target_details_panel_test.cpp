#include <optional>
#include <string>

#include <gtest/gtest.h>

#include <QItemSelectionModel>

#include "gui/project_tree_panel.h"
#include "gui/target_details_panel.h"
#include "model/project.h"
#include "model/project_tree_model.h"
#include "model/target_details_model.h"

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
