#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>

#include "temp_folder.h"
#include "gui/open_read_only_dialog.h"

using namespace agentic_cmake::gui;

namespace {

namespace fs = std::filesystem;

fs::path test_dir() {
    const auto* info = ::testing::UnitTest::GetInstance()->current_test_info();
    const auto dir = agentic_cmake::tests::process_temp_folder() / "open_read_only_dialog_test" / info->name();
    fs::remove_all(dir);
    fs::create_directories(dir);
    std::ofstream(dir / "CMakeLists.txt") << "project(x)\n";
    return fs::canonical(dir);
}

QString text_of(const fs::path& path) { return QString::fromStdString(path.string()); }

void expect_refused_with_message(const OpenReadOnlyCheck& check) {
    EXPECT_FALSE(check.ok);
    EXPECT_FALSE(check.message.isEmpty());
}

}  // namespace

TEST(OpenReadOnlyDialog, HttpsUrlIsAccepted) {
    const auto check = open_read_only_check("https://github.com/o/r");
    EXPECT_TRUE(check.ok);
    EXPECT_TRUE(check.message.isEmpty());
}

TEST(OpenReadOnlyDialog, HttpUrlIsAccepted) {
    const auto check = open_read_only_check("http://example.com/project/CMakeLists.txt");
    EXPECT_TRUE(check.ok);
    EXPECT_TRUE(check.message.isEmpty());
}

TEST(OpenReadOnlyDialog, UrlSurroundedBySpacesIsAccepted) {
    EXPECT_TRUE(open_read_only_check("  https://gitlab.com/o/r  ").ok);
}

TEST(OpenReadOnlyDialog, EmptyTextIsRefusedWithMessage) {
    expect_refused_with_message(open_read_only_check(""));
}

TEST(OpenReadOnlyDialog, BlankTextIsRefusedWithMessage) {
    expect_refused_with_message(open_read_only_check("   \t"));
}

TEST(OpenReadOnlyDialog, FtpUrlIsRefusedWithMessageNamingTheScheme) {
    const auto check = open_read_only_check("ftp://host/CMakeLists.txt");
    expect_refused_with_message(check);
    EXPECT_TRUE(check.message.contains("ftp"));
}

TEST(OpenReadOnlyDialog, FileUrlIsRefusedWithMessage) {
    expect_refused_with_message(open_read_only_check("file:///tmp/CMakeLists.txt"));
}

TEST(OpenReadOnlyDialog, UrlWithoutHostIsRefusedWithMessage) {
    expect_refused_with_message(open_read_only_check("https://"));
}

TEST(OpenReadOnlyDialogDisk, ExistingCMakeListsIsAcceptedWithoutMessage) {
    const auto dir = test_dir();
    const auto check = open_read_only_check(text_of(dir / "CMakeLists.txt"));
    EXPECT_TRUE(check.ok);
    EXPECT_TRUE(check.message.isEmpty());
}

TEST(OpenReadOnlyDialogDisk, MissingLocalFileIsRefusedWithMessageNamingIt) {
    const auto dir = test_dir();
    const auto missing = text_of(dir / "missing" / "CMakeLists.txt");
    const auto check = open_read_only_check(missing);
    EXPECT_FALSE(check.ok);
    EXPECT_TRUE(check.message.contains(missing));
}

TEST(OpenReadOnlyDialogDisk, FolderIsRefusedWithMessageSayingAFolderIsNotACMakeLists) {
    const auto dir = test_dir();
    const auto check = open_read_only_check(text_of(dir));
    expect_refused_with_message(check);
    EXPECT_TRUE(check.message.contains("folder"));
    EXPECT_TRUE(check.message.contains("CMakeLists.txt"));
    EXPECT_FALSE(check.message.contains("does not exist"));
}

TEST(OpenReadOnlyDialogDisk, ExistingFileThatIsNotACMakeListsIsRefusedWithMessage) {
    const auto dir = test_dir();
    const auto notes = dir / "notes.txt";
    std::ofstream(notes) << "notes\n";
    const auto check = open_read_only_check(text_of(notes));
    expect_refused_with_message(check);
    EXPECT_TRUE(check.message.contains("CMakeLists.txt"));
    EXPECT_FALSE(check.message.contains("does not exist"));
}
