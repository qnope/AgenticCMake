// The enabled state of the condition and option actions of the panels, and when an option edit asks confirmation.
#include <algorithm>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "gui/project_tree_panel.h"
#include "gui/target_details_panel.h"
#include "gui/variables_panel.h"
#include "model/option_rows.h"
#include "model/pending_project.h"
#include "model/project.h"
#include "model/project_tree_model.h"
#include "model/target_details_model.h"
#include "tool/command_stack.h"
#include "tool/edit_commands.h"
#include "tool/option_usage.h"

using namespace agentic_cmake;
using cmake::BlockCondition;
using cmake::OptionTerm;
using model::CallLock;
using model::DeclaredOption;
using model::Directory;
using model::OptionRow;
using model::PendingProject;
using model::Project;
using model::SettingCategory;
using model::SettingValue;
using model::Target;
using model::TargetDetailsModel;
using model::TargetType;
using model::Visibility;

namespace {

SettingValue value(std::string text, CallLock lock = CallLock::None) {
    return {.value = std::move(text),
            .visibility = Visibility::Private,
            .call = {.file = "CMakeLists.txt", .line = 2, .lock = lock}};
}

DeclaredOption enable_tests() {
    return {.name = "ENABLE_TESTS", .help = "Build the tests", .file = "CMakeLists.txt", .line = 3, .editable = true};
}

// The top directory with app (definitions A, unlocked, and IN_IF, locked); tests/ under ENABLE_TESTS, its
// condition editable; lib/, whose condition is not editable.
PendingProject sample_pending() {
    Target app{.name = "app", .type = TargetType::Executable, .definition_file = "CMakeLists.txt", .editable = true};
    app.declared.compile_definitions = {value("A"), value("IN_IF", CallLock::Block)};
    const BlockCondition tests_condition{.option = OptionTerm{.name = "ENABLE_TESTS"}};
    return {.source_folder = "/work/proj",
            .project = Project{{Directory{.source_path = ".", .subdirectories = {1, 2}, .targets = {"app"}},
                                Directory{.source_path = "tests", .parent = 0, .condition = tests_condition,
                                          .condition_editable = true},
                                Directory{.source_path = "lib", .parent = 0}},
                               {app},
                               {},
                               {},
                               {},
                               {enable_tests()}}};
}

// The node of the directory at `path` in the tree, under `parent`.
QModelIndex directory_node(const QAbstractItemModel& tree, const std::string& path, const QModelIndex& parent = {}) {
    for (int row = 0; row < tree.rowCount(parent); ++row) {
        const auto child = tree.index(row, 0, parent);
        if (gui::target_name(child).empty() &&
            child.data(model::ProjectTreeModel::ValueRole).toString().toStdString() == path) {
            return child;
        }
        if (const auto found = directory_node(tree, path, child); found.isValid()) {
            return found;
        }
    }
    return {};
}

std::optional<gui::TreeMenuEntry> condition_entry(const std::vector<gui::TreeMenuEntry>& entries) {
    const auto found = std::ranges::find(entries, gui::TreeAction::DirectoryCondition, &gui::TreeMenuEntry::action);
    return found == entries.end() ? std::nullopt : std::optional{*found};
}

class TargetPanelActions : public testing::Test {
protected:
    QModelIndex cell(const QString& text, int column) const {
        return details_
            .find([&](const model::DetailsNode& node) {
                return node.category && QString::fromStdString(node.text) == text;
            })
            .siblingAtColumn(column);
    }

    tool::CommandStack stack_;
    tool::EditSession session_{stack_, sample_pending()};
    TargetDetailsModel details_{session_.pending(), session_.loaded(), "app",
                                [](const std::string&, const model::ValueEdit&) { return true; }};
};

class TreeMenuActions : public testing::Test {
protected:
    TreeMenuActions() { icons_.setSourceModel(&tree_); }

    std::optional<gui::TreeMenuEntry> condition_of(const std::string& path, bool read_only) const {
        return condition_entry(gui::tree_menu_entries(directory_node(icons_, path), read_only, project_));
    }

    Project project_ = sample_pending().project;
    model::ProjectTreeModel tree_{project_, "proj"};
    gui::ProjectTreeIcons icons_;
};

}  // namespace

TEST_F(TargetPanelActions, TheConditionCellOfAnEditableValueGivesTheValue) {
    const auto chosen = gui::condition_value(details_, cell("A", TargetDetailsModel::ConditionColumn), false);

    ASSERT_TRUE(chosen.has_value());
    EXPECT_EQ(*chosen, (gui::ValueRef{.category = SettingCategory::CompileDefinitions, .index = 0}));
}

TEST_F(TargetPanelActions, ALockedValueOrAnotherCellGivesNoValue) {
    EXPECT_FALSE(gui::condition_value(details_, cell("IN_IF", TargetDetailsModel::ConditionColumn), false));
    EXPECT_FALSE(gui::condition_value(details_, cell("A", TargetDetailsModel::ValueColumn), false));
    EXPECT_FALSE(gui::condition_value(details_, cell("A", TargetDetailsModel::VisibilityColumn), false));
    EXPECT_FALSE(gui::condition_value(details_, {}, false));
}

TEST_F(TargetPanelActions, ReadOnlyGivesNoValue) {
    EXPECT_FALSE(gui::condition_value(details_, cell("A", TargetDetailsModel::ConditionColumn), true));
}

TEST_F(TreeMenuActions, ADirectoryWithAnEditableConditionOffersConditionEnabled) {
    const auto entry = condition_of("tests", false);

    ASSERT_TRUE(entry.has_value());
    EXPECT_EQ(entry->text, QString("Condition…"));
    EXPECT_TRUE(entry->enabled);
}

TEST_F(TreeMenuActions, ADirectoryWhoseConditionIsNotEditableHasConditionDisabled) {
    const auto entry = condition_of("lib", false);

    ASSERT_TRUE(entry.has_value());
    EXPECT_FALSE(entry->enabled);
}

TEST_F(TreeMenuActions, TheTopLevelDirectoryHasNoCondition) {
    EXPECT_FALSE(condition_of(".", false).has_value());
}

TEST_F(TreeMenuActions, ReadOnlyDisablesCondition) {
    const auto entry = condition_of("tests", true);

    ASSERT_TRUE(entry.has_value());
    EXPECT_FALSE(entry->enabled);
}

TEST(OptionButtons, NewOptionIsEnabledOnAnyRowEditAndDeleteOnlyOnAnEditableOption) {
    using gui::OptionButtons;
    EXPECT_EQ(gui::option_buttons(std::nullopt, false), (OptionButtons{.create = true}));
    EXPECT_EQ(gui::option_buttons(OptionRow{}, false), (OptionButtons{.create = true}));
    EXPECT_EQ(gui::option_buttons(OptionRow{.option = true}, false), (OptionButtons{.create = true}));
    EXPECT_EQ(gui::option_buttons(OptionRow{.option = true, .editable = true}, false),
              (OptionButtons{.create = true, .edit = true, .remove = true}));
}

TEST(OptionButtons, ReadOnlyDisablesEveryButton) {
    EXPECT_EQ(gui::option_buttons(OptionRow{.option = true, .editable = true}, true), gui::OptionButtons{});
    EXPECT_EQ(gui::option_buttons(std::nullopt, true), gui::OptionButtons{});
}

TEST(OptionConfirmation, AnEmptyReportAsksNoConfirmation) { EXPECT_FALSE(gui::confirmation_text({})); }

TEST(OptionConfirmation, AReportIsShownInTheConfirmation) {
    const auto text = gui::confirmation_text({"tests: no condition", "cmake/x.cmake:4: not changed"});

    ASSERT_TRUE(text.has_value());
    EXPECT_TRUE(text->contains("tests: no condition"));
    EXPECT_TRUE(text->contains("cmake/x.cmake:4: not changed"));
}

TEST(OptionConfirmation, AnEditThatKeepsTheNameHasAnEmptyReport) {
    const std::vector<tool::LockedUse> uses{{.file = "CMakeLists.txt", .line = 9}};

    EXPECT_TRUE(gui::edit_usage_report(sample_pending(), "ENABLE_TESTS",
                                       {.name = "ENABLE_TESTS", .help = "Other help", .default_on = true}, uses)
                    .empty());
}

TEST(OptionConfirmation, ARenameHasTheRenameReport) {
    const auto pending = sample_pending();
    const std::vector<tool::LockedUse> uses{{.file = "CMakeLists.txt", .line = 9}};

    const cmake::OptionCall renamed{.name = "WITH_TESTS", .help = "Build the tests", .default_on = false};

    const auto report = gui::edit_usage_report(pending, "ENABLE_TESTS", renamed, uses);

    EXPECT_EQ(report, tool::rename_usage_report(pending, "ENABLE_TESTS", "WITH_TESTS", uses));
    EXPECT_FALSE(report.empty());
}

TEST(OptionLockedUses, TheLockedUsesOfEachDeclaredOptionAreReadFromTheTexts) {
    const loader::FileTexts texts{{"CMakeLists.txt", "project(demo)\n"
                                                     "option(ENABLE_TESTS \"Build the tests\" OFF)\n"
                                                     "if(ENABLE_TESTS)\n"
                                                     "    add_subdirectory(tests)\n"
                                                     "endif()\n"
                                                     "message(STATUS \"${ENABLE_TESTS}\")\n"}};
    auto option = enable_tests();
    option.line = 2;
    const Project project{{Directory{.source_path = "."}}, {}, {}, {}, {}, {option}};

    const auto uses = gui::option_locked_uses(texts, project);

    ASSERT_TRUE(uses.contains("ENABLE_TESTS"));
    EXPECT_EQ(uses.at("ENABLE_TESTS"), (std::vector<tool::LockedUse>{{.file = "CMakeLists.txt", .line = 6}}));
}
