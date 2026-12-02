#include <gtest/gtest.h>

#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>

#include <filesystem>
#include <fstream>
#include <optional>

#include "test_application.h"

import agentic_cmake.gui.open_project_dialog;

using agentic_cmake::gui::OpenProjectDialog;

namespace {

namespace fs = std::filesystem;

struct ApplicationEnvironment : testing::Environment {
    void SetUp() override { test_application(); }
};
[[maybe_unused]] testing::Environment* const application_environment =
    testing::AddGlobalTestEnvironment(new ApplicationEnvironment);

fs::path test_dir() {
    const auto* info = ::testing::UnitTest::GetInstance()->current_test_info();
    const auto dir = fs::temp_directory_path() / "agentic_cmake_open_project_dialog_test" / info->name();
    fs::remove_all(dir);
    fs::create_directories(dir / "source");
    std::ofstream(dir / "source" / "CMakeLists.txt") << "project(x)\n";
    return fs::canonical(dir);
}

void write_cache(const fs::path& build, const fs::path& home) {
    fs::create_directories(build);
    std::ofstream(build / "CMakeCache.txt") << "CMAKE_HOME_DIRECTORY:INTERNAL=" << home.generic_string() << "\n";
}

QString text_of(const fs::path& path) { return QString::fromStdString(path.string()); }

QLineEdit& cmake_field(OpenProjectDialog& dialog) { return *dialog.findChild<QLineEdit*>("cmake_lists_path"); }
QLineEdit& build_field(OpenProjectDialog& dialog) { return *dialog.findChild<QLineEdit*>("build_folder"); }
QLabel& message(OpenProjectDialog& dialog) { return *dialog.findChild<QLabel*>("message"); }
bool ok_enabled(OpenProjectDialog& dialog) {
    return dialog.findChild<QDialogButtonBox*>("buttons")->button(QDialogButtonBox::Ok)->isEnabled();
}

}  // namespace

TEST(OpenProjectDialog, EmptyCMakeListsPathDisablesOk) {
    OpenProjectDialog dialog;
    cmake_field(dialog).setText("");
    EXPECT_FALSE(ok_enabled(dialog));
}

TEST(OpenProjectDialog, MissingCMakeListsPathDisablesOk) {
    const auto dir = test_dir();
    OpenProjectDialog dialog;
    cmake_field(dialog).setText(text_of(dir / "missing" / "CMakeLists.txt"));
    EXPECT_FALSE(ok_enabled(dialog));
}

TEST(OpenProjectDialog, ValidDefaultBuildFolderIsPrefilled) {
    const auto dir = test_dir();
    write_cache(dir / "source" / "build", dir / "source");
    OpenProjectDialog dialog;
    cmake_field(dialog).setText(text_of(dir / "source" / "CMakeLists.txt"));
    EXPECT_EQ(build_field(dialog).text(), text_of(dir / "source" / "build"));
    EXPECT_TRUE(ok_enabled(dialog));
}

TEST(OpenProjectDialog, NoDefaultBuildFolderLeavesFieldEmpty) {
    const auto dir = test_dir();
    OpenProjectDialog dialog;
    cmake_field(dialog).setText(text_of(dir / "source" / "CMakeLists.txt"));
    EXPECT_TRUE(build_field(dialog).text().isEmpty());
    EXPECT_TRUE(ok_enabled(dialog));
}

TEST(OpenProjectDialog, BuildFolderWithoutCacheDisablesOkWithMessage) {
    const auto dir = test_dir();
    fs::create_directories(dir / "empty");
    OpenProjectDialog dialog;
    cmake_field(dialog).setText(text_of(dir / "source" / "CMakeLists.txt"));
    build_field(dialog).setText(text_of(dir / "empty"));
    EXPECT_FALSE(ok_enabled(dialog));
    EXPECT_FALSE(message(dialog).isHidden());
    EXPECT_TRUE(message(dialog).text().contains("CMakeCache.txt"));
}

TEST(OpenProjectDialog, BuildFolderOfAnotherProjectDisablesOkWithReason) {
    const auto dir = test_dir();
    write_cache(dir / "other_build", dir / "other");
    OpenProjectDialog dialog;
    cmake_field(dialog).setText(text_of(dir / "source" / "CMakeLists.txt"));
    build_field(dialog).setText(text_of(dir / "other_build"));
    EXPECT_FALSE(ok_enabled(dialog));
    EXPECT_FALSE(message(dialog).isHidden());
    EXPECT_TRUE(message(dialog).text().contains("another source"));
}

TEST(OpenProjectDialog, ClearedBuildFolderIsAccepted) {
    const auto dir = test_dir();
    write_cache(dir / "source" / "build", dir / "source");
    OpenProjectDialog dialog;
    cmake_field(dialog).setText(text_of(dir / "source" / "CMakeLists.txt"));
    build_field(dialog).setText(text_of(dir / "nowhere"));
    build_field(dialog).clear();
    EXPECT_TRUE(ok_enabled(dialog));
    EXPECT_TRUE(message(dialog).isHidden());
    EXPECT_EQ(dialog.build_folder(), std::nullopt);
    EXPECT_EQ(dialog.cmake_lists_path(), dir / "source" / "CMakeLists.txt");
}

TEST(OpenProjectDialog, AcceptedDialogReturnsBothPaths) {
    const auto dir = test_dir();
    write_cache(dir / "source" / "build", dir / "source");
    OpenProjectDialog dialog;
    cmake_field(dialog).setText(text_of(dir / "source" / "CMakeLists.txt"));
    dialog.findChild<QDialogButtonBox*>("buttons")->button(QDialogButtonBox::Ok)->click();
    EXPECT_EQ(dialog.result(), QDialog::Accepted);
    EXPECT_EQ(dialog.cmake_lists_path(), dir / "source" / "CMakeLists.txt");
    EXPECT_EQ(dialog.build_folder(), std::optional<fs::path>(dir / "source" / "build"));
}

TEST(OpenProjectDialog, ShownMessageFitsInTheDialog) {
    const auto dir = test_dir();
    write_cache(dir / "other" / "build", dir / "other");
    OpenProjectDialog dialog;
    dialog.show();
    cmake_field(dialog).setText(text_of(dir / "source" / "CMakeLists.txt"));
    build_field(dialog).setText(text_of(dir / "other" / "build"));
    QCoreApplication::processEvents();
    ASSERT_TRUE(message(dialog).isVisible());
    const auto size = dialog.size();
    const auto hint = dialog.sizeHint();
    EXPECT_GE(size.width(), hint.width());
    EXPECT_GE(size.height(), hint.height());
    for (auto* child : dialog.findChildren<QWidget*>()) {
        if (!child->isVisible() || child->objectName().isEmpty()) {  // unnamed: Qt internals
            continue;
        }
        const auto min = child->minimumSizeHint();
        EXPECT_GE(child->width(), min.width()) << child->objectName().toStdString();
        EXPECT_GE(child->height(), min.height()) << child->objectName().toStdString();
        if (child->objectName() == "message") {
            EXPECT_GE(child->height(), child->heightForWidth(child->width()));
        }
    }
}
