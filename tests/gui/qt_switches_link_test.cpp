#include <string>
#include <vector>

#include <gtest/gtest.h>

#include <QItemSelectionModel>

#include "gui/link_package_dialog.h"
#include "gui/project_tree_panel.h"
#include "gui/target_selection_link.h"
#include "model/pending_project.h"
#include "model/project.h"
#include "model/project_tree_model.h"
#include "model/qt_auto.h"
#include "model/qt_switch_state.h"
#include "tool/project_tools.h"

using namespace agentic_cmake;
using model::Directory;
using model::Project;
using model::Target;
using model::TargetType;
using model::Visibility;

namespace {

// A project whose root directory holds app and the subdirectory core; the project's AUTORCC is ON.
Project qt_project() {
    auto app = Target{.name = "app", .type = TargetType::Executable, .directory = 0,
                      .definition_file = "CMakeLists.txt", .definition_line = 3, .editable = true};
    app.qt_auto.uic = {.on = true};
    auto core = Target{.name = "core", .type = TargetType::StaticLibrary, .directory = 1,
                       .definition_file = "core/CMakeLists.txt", .definition_line = 1, .editable = true};
    return Project{{Directory{.source_path = ".", .subdirectories = {1}, .targets = {"app"}},
                    Directory{.source_path = "core", .parent = 0, .targets = {"core"}}},
                   {app, core},
                   {},
                   {},
                   model::ProjectQtAuto{.rcc = {.on = true, .source = model::ProjectAutoSource::Set}}};
}

// The node of the directory at this source path.
QModelIndex directory_node(const QAbstractItemModel& icons, const std::string& path, const QModelIndex& parent = {}) {
    for (int row = 0; row < icons.rowCount(parent); ++row) {
        const auto child = icons.index(row, 0, parent);
        if (gui::target_name(child).empty() &&
            child.data(model::ProjectTreeModel::ValueRole).toString().toStdString() == path) {
            return child;
        }
        if (const auto found = directory_node(icons, path, child); found.isValid()) {
            return found;
        }
    }
    return {};
}

// The Target panel's link on the tools of qt_project().
class QtSwitchesLinkTest : public testing::Test {
protected:
    QtSwitchesLinkTest() {
        icons_.setSourceModel(&tree_);
        tools_.loaded({.kind = tool::LoadKind::Open, .project = qt_project(), .source_folder = "/demo"});
        link_.set_tools(tools_);
    }

    void select(const QModelIndex& index) { selection_.setCurrentIndex(index, QItemSelectionModel::ClearAndSelect); }

    [[nodiscard]] Project pending() const { return tools_.project().value().project; }

    model::ProjectTreeModel tree_{qt_project(), "root"};
    gui::ProjectTreeIcons icons_;
    QItemSelectionModel selection_{&icons_};
    tool::ProjectTools tools_{{}};
    gui::TargetSelectionLink link_{selection_, [] {}};
};

// The Target panel's link on qt_project() opened read-only: shown without tools, as the main window does.
class ReadOnlyQtSwitchesLinkTest : public testing::Test {
protected:
    ReadOnlyQtSwitchesLinkTest() {
        icons_.setSourceModel(&tree_);
        link_.set_project(qt_project());
        link_.set_read_only(true);
    }

    void select(const QModelIndex& index) { selection_.setCurrentIndex(index, QItemSelectionModel::ClearAndSelect); }

    model::ProjectTreeModel tree_{qt_project(), "root"};
    gui::ProjectTreeIcons icons_;
    QItemSelectionModel selection_{&icons_};
    gui::TargetSelectionLink link_{selection_, [] {}};
};

}  // namespace

TEST_F(QtSwitchesLinkTest, NoCurrentIndexHasNoSwitches) { EXPECT_FALSE(link_.qt_switches().has_value()); }

TEST_F(QtSwitchesLinkTest, TargetNodeGivesTheSwitchesOfTheTarget) {
    select(gui::target_index(icons_, "app"));

    const auto switches = link_.qt_switches();

    ASSERT_TRUE(switches.has_value());
    EXPECT_EQ(*switches, model::target_qt_switches(pending(), *pending().find_target("app"), false));
    EXPECT_TRUE(switches->uic.checked);
    EXPECT_EQ(switches->rcc.label, "AUTORCC (project)");
}

TEST_F(QtSwitchesLinkTest, RootDirectoryNodeGivesTheProjectSwitchesAndNoTarget) {
    select(directory_node(icons_, "."));

    const auto switches = link_.qt_switches();

    ASSERT_TRUE(switches.has_value());
    EXPECT_EQ(*switches, model::project_qt_switches(pending().qt_auto(), false));
    EXPECT_FALSE(switches->moc.checked);
    EXPECT_TRUE(switches->rcc.checked);
    EXPECT_TRUE(switches->moc.enabled);
    EXPECT_FALSE(link_.header().has_value());
}

TEST_F(QtSwitchesLinkTest, AnotherDirectoryNodeHasNoSwitchesAndNoTarget) {
    select(directory_node(icons_, "core"));

    EXPECT_FALSE(link_.qt_switches().has_value());
    EXPECT_FALSE(link_.header().has_value());
}

TEST_F(QtSwitchesLinkTest, ClickOnATargetSwitchTurnsItOnTheTarget) {
    select(gui::target_index(icons_, "core"));

    ASSERT_TRUE(link_.set_qt_auto(model::QtAuto::Moc, true).has_value());

    EXPECT_TRUE(pending().find_target("core")->qt_auto.moc.on);
    EXPECT_FALSE(pending().qt_auto().moc.on);
    EXPECT_TRUE(link_.qt_switches()->moc.checked);
}

TEST_F(QtSwitchesLinkTest, ClickOnARootSwitchTurnsTheProjectSwitch) {
    select(directory_node(icons_, "."));

    ASSERT_TRUE(link_.set_qt_auto(model::QtAuto::Moc, true).has_value());

    EXPECT_TRUE(pending().qt_auto().moc.on);
    EXPECT_EQ(pending().find_target("core")->qt_auto.moc.origin, model::AutoOrigin::Inherited);
    EXPECT_TRUE(link_.qt_switches()->moc.checked);
}

TEST_F(QtSwitchesLinkTest, RefusedSwitchGivesItsMessage) {
    select(gui::target_index(icons_, "app"));

    const auto done = link_.set_qt_auto(model::QtAuto::Rcc, false);

    ASSERT_FALSE(done.has_value());
    EXPECT_FALSE(done.error().empty());
}

TEST_F(QtSwitchesLinkTest, ClickOnAnotherDirectoryChangesNothing) {
    select(directory_node(icons_, "core"));

    EXPECT_FALSE(link_.set_qt_auto(model::QtAuto::Moc, true).has_value());

    EXPECT_FALSE(pending().qt_auto().moc.on);
    EXPECT_EQ(tools_.state().undo_text, "");
}

TEST_F(ReadOnlyQtSwitchesLinkTest, ReadOnlyDisablesEveryProjectSwitchAndRefusesTheClick) {
    select(directory_node(icons_, "."));

    const auto switches = link_.qt_switches();

    ASSERT_TRUE(switches.has_value());
    EXPECT_FALSE(switches->moc.enabled);
    EXPECT_FALSE(switches->uic.enabled);
    EXPECT_FALSE(switches->rcc.enabled);
    EXPECT_TRUE(switches->rcc.checked);
    EXPECT_FALSE(link_.set_qt_auto(model::QtAuto::Moc, true).has_value());
}

TEST_F(ReadOnlyQtSwitchesLinkTest, ReadOnlyDisablesEveryTargetSwitch) {
    select(gui::target_index(icons_, "app"));

    const auto switches = link_.qt_switches();

    ASSERT_TRUE(switches.has_value());
    EXPECT_FALSE(switches->moc.enabled);
    EXPECT_FALSE(switches->uic.enabled);
    EXPECT_TRUE(switches->uic.checked);
}

TEST_F(QtSwitchesLinkTest, QtModeOfTheLinkDialogLinksTheModules) {
    select(gui::target_index(icons_, "app"));

    ASSERT_TRUE(link_.link(gui::LinkPackageFields{
                         .mode = gui::LinkPackageMode::Qt, .qt_modules = {"Widgets", "Network"}, .add_to_vcpkg = true})
                    .has_value());

    const auto links = pending().find_target("app")->declared.links;
    ASSERT_EQ(links.size(), 2U);
    EXPECT_EQ(links[0].value, "Qt6::Widgets");
    EXPECT_EQ(links[1].value, "Qt6::Network");
    EXPECT_EQ(links[0].visibility, Visibility::Private);
    const auto modules = tools_.project().value().qt_modules;
    EXPECT_EQ(modules, (std::vector<model::LinkedQtModule>{{"Widgets", true}, {"Network", true}}));
}

TEST_F(QtSwitchesLinkTest, QtModeWithoutVcpkgLinksTheModulesWithoutVcpkg) {
    select(gui::target_index(icons_, "core"));

    ASSERT_TRUE(
        link_.link(gui::LinkPackageFields{.mode = gui::LinkPackageMode::Qt, .qt_modules = {"Sql"}}).has_value());

    EXPECT_EQ(pending().find_target("core")->declared.links.at(0).visibility, Visibility::Private);
    EXPECT_EQ(tools_.project().value().qt_modules, (std::vector<model::LinkedQtModule>{{"Sql", false}}));
}

TEST_F(QtSwitchesLinkTest, VcpkgModeOfTheLinkDialogLinksThePackage) {
    select(gui::target_index(icons_, "app"));

    ASSERT_TRUE(link_.link(gui::LinkPackageFields{.port = "fmt", .find_package_name = "fmt",
                                                  .imported_target = "fmt::fmt"})
                    .has_value());

    EXPECT_EQ(pending().find_target("app")->declared.links.at(0).value, "fmt::fmt");
    EXPECT_EQ(tools_.project().value().packages.at(0).port, "fmt");
}
