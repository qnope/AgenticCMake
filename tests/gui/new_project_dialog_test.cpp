#include <filesystem>
#include <fstream>

#include <gtest/gtest.h>

#include "temp_folder.h"
#include "gui/new_project_dialog.h"

using namespace agentic_cmake::gui;

namespace {

namespace fs = std::filesystem;

// An empty folder of its own for the running test.
QString test_folder() {
    const auto* info = ::testing::UnitTest::GetInstance()->current_test_info();
    const auto folder = agentic_cmake::tests::process_temp_folder() / "new_project_dialog_test" / info->name();
    fs::remove_all(folder);
    fs::create_directories(folder);
    return QString::fromStdString(folder.string());
}

}  // namespace

TEST(NewProjectDialog, EmptyNameDisablesOkWithAMessage) {
    const auto check = new_project_check("", "/any/parent");
    EXPECT_FALSE(check.ok);
    EXPECT_FALSE(check.message.isEmpty());
}

TEST(NewProjectDialog, NameWithASpaceDisablesOkWithAMessage) {
    const auto check = new_project_check("My App", "/any/parent");
    EXPECT_FALSE(check.ok);
    EXPECT_FALSE(check.message.isEmpty());
}

TEST(NewProjectDialogDisk, ValidNameInAnExistingFolderEnablesOkWithoutMessage) {
    const auto check = new_project_check("My_App", test_folder());
    EXPECT_TRUE(check.ok);
    EXPECT_TRUE(check.message.isEmpty());
}

TEST(NewProjectDialogDisk, MissingParentDisablesOkWithAMessage) {
    const auto check = new_project_check("My_App", test_folder() + "/missing");
    EXPECT_FALSE(check.ok);
    EXPECT_FALSE(check.message.isEmpty());
}

TEST(NewProjectDialogDisk, EmptyParentDisablesOk) {
    EXPECT_FALSE(new_project_check("My_App", "").ok);
}

TEST(NewProjectDialogDisk, ExistingNonEmptyFolderDisablesOkWithAMessage) {
    const auto parent = test_folder();
    fs::create_directories(parent.toStdString() + "/My_App");
    std::ofstream(parent.toStdString() + "/My_App/CMakeLists.txt") << "project(x)\n";
    const auto check = new_project_check("My_App", parent);
    EXPECT_FALSE(check.ok);
    EXPECT_FALSE(check.message.isEmpty());
}
