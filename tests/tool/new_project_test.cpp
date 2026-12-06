#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include <QString>
#include <QtLogging>

#include "temp_folder.h"
#include "tool/new_project.h"

using namespace agentic_cmake::model;
using namespace agentic_cmake::tool;

namespace {

namespace fs = std::filesystem;

// The text of the file at `path` among the files of a new project, or a message that says it is missing.
std::string text_of(const std::vector<NewProjectFile>& files, const fs::path& path) {
    for (const auto& file : files) {
        if (file.path == path) {
            return file.text;
        }
    }
    return "<no file " + path.generic_string() + ">";
}

std::string read_file(const fs::path& path) {
    std::ifstream stream(path, std::ios::binary);
    std::ostringstream text;
    text << stream.rdbuf();
    return text.str();
}

// An empty folder of its own for the running test.
fs::path test_folder() {
    const auto* info = ::testing::UnitTest::GetInstance()->current_test_info();
    const auto folder = agentic_cmake::tests::process_temp_folder() / "new_project_test" / info->name();
    fs::remove_all(folder);
    fs::create_directories(folder);
    return folder;
}

// The warnings Qt prints while it lives, recorded instead of printed.
class RecordedWarnings {
public:
    RecordedWarnings() : previous_(qInstallMessageHandler(&record)) { warnings().clear(); }
    ~RecordedWarnings() { qInstallMessageHandler(previous_); }
    RecordedWarnings(const RecordedWarnings&) = delete;
    RecordedWarnings& operator=(const RecordedWarnings&) = delete;

    static std::vector<std::string>& warnings() {
        static std::vector<std::string> recorded;
        return recorded;
    }

private:
    static void record(QtMsgType type, const QMessageLogContext&, const QString& message) {
        if (type != QtDebugMsg && type != QtInfoMsg) {
            warnings().push_back(message.toStdString());
        }
    }

    QtMessageHandler previous_;
};

}  // namespace

TEST(NewProject, HasTheFiveFiles) {
    std::vector<fs::path> paths;
    for (const auto& file : new_project_files("My_App")) {
        paths.push_back(file.path);
    }
    EXPECT_EQ(paths, (std::vector<fs::path>{"CMakeLists.txt", "src/CMakeLists.txt", "src/main.cpp", "vcpkg.json",
                                            "CMakePresets.json"}));
}

TEST(NewProject, TopLevelCMakeListsDeclaresTheProjectAndItsSrcFolder) {
    EXPECT_EQ(text_of(new_project_files("My_App"), "CMakeLists.txt"),
              "cmake_minimum_required(VERSION 4.5)\n"
              "project(My_App LANGUAGES CXX)\n"
              "\n"
              "add_subdirectory(src)\n");
}

TEST(NewProject, SrcCMakeListsDefinesTheExecutableWithItsSourceAndCxx26) {
    EXPECT_EQ(text_of(new_project_files("My_App"), "src/CMakeLists.txt"),
              "add_executable(My_App)\n"
              "target_sources(My_App PRIVATE main.cpp)\n"
              "target_compile_features(My_App PRIVATE cxx_std_26)\n");
}

TEST(NewProject, MainReturnsZero) {
    EXPECT_EQ(text_of(new_project_files("My_App"), "src/main.cpp"), "int main() { return 0; }\n");
}

TEST(NewProject, VcpkgManifestNameIsLowerCaseWithDashes) {
    EXPECT_EQ(text_of(new_project_files("My_App"), "vcpkg.json"),
              "{\n"
              "  \"name\": \"my-app\",\n"
              "  \"version-string\": \"0.1.0\",\n"
              "  \"dependencies\": []\n"
              "}\n");
}

TEST(NewProject, PresetsHaveTheDefaultPresetBuildingInBuildWithVcpkg) {
    EXPECT_EQ(text_of(new_project_files("My_App"), "CMakePresets.json"),
              "{\n"
              "  \"version\": 6,\n"
              "  \"configurePresets\": [\n"
              "    {\n"
              "      \"name\": \"default\",\n"
              "      \"binaryDir\": \"${sourceDir}/build\",\n"
              "      \"toolchainFile\": \"$env{VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake\"\n"
              "    }\n"
              "  ]\n"
              "}\n");
}

TEST(NewProject, EmptyNameIsRefused) {
    const auto checked = check_new_project("", "/any/parent");
    ASSERT_FALSE(checked.has_value());
    EXPECT_FALSE(checked.error().empty());
}

TEST(NewProject, NameWithACharacterOutsideTheAllowedOnesIsRefused) {
    for (const auto* name : {"My App", "a/b", "a.b", "é", "a+b", "a\\b"}) {
        const auto checked = check_new_project(name, "/any/parent");
        ASSERT_FALSE(checked.has_value()) << name;
        EXPECT_FALSE(checked.error().empty()) << name;
    }
}

TEST(NewProject, RefusingPrintsNoQtWarning) {
    const RecordedWarnings recorded;
    EXPECT_FALSE(check_new_project("", "/any/parent").has_value());
    EXPECT_FALSE(check_new_project("My App", "/any/parent").has_value());
    EXPECT_EQ(RecordedWarnings::warnings(), std::vector<std::string>{});
}

TEST(NewProjectDisk, CheckingAndWritingPrintNoQtWarning) {
    const RecordedWarnings recorded;
    const auto parent = test_folder();
    EXPECT_FALSE(check_new_project("App", parent / "missing").has_value());
    fs::create_directories(parent / "Full" / "src");
    EXPECT_FALSE(check_new_project("Full", parent).has_value());
    EXPECT_TRUE(write_new_project("App", parent).has_value());
    fs::create_directories(parent / "Bad" / "src" / "main.cpp");
    EXPECT_FALSE(write_new_project("Bad", parent).has_value());
    EXPECT_EQ(RecordedWarnings::warnings(), std::vector<std::string>{});
}

TEST(NewProjectDisk, MissingParentIsRefused) {
    const auto checked = check_new_project("App", test_folder() / "missing");
    ASSERT_FALSE(checked.has_value());
    EXPECT_FALSE(checked.error().empty());
}

TEST(NewProjectDisk, NewFolderWithEveryAllowedCharacterIsAccepted) {
    const auto checked = check_new_project("Az09_-z", test_folder());
    EXPECT_TRUE(checked.has_value()) << checked.error();
}

TEST(NewProjectDisk, ExistingEmptyFolderIsAccepted) {
    const auto parent = test_folder();
    fs::create_directories(parent / "App");
    const auto checked = check_new_project("App", parent);
    EXPECT_TRUE(checked.has_value()) << checked.error();
}

TEST(NewProjectDisk, ExistingNonEmptyFolderIsRefused) {
    const auto parent = test_folder();
    fs::create_directories(parent / "App");
    std::ofstream(parent / "App" / "notes.txt") << "notes\n";
    const auto checked = check_new_project("App", parent);
    ASSERT_FALSE(checked.has_value());
    EXPECT_FALSE(checked.error().empty());
}

TEST(NewProjectDisk, ExistingFileWithTheNameIsRefused) {
    const auto parent = test_folder();
    std::ofstream(parent / "App") << "a file\n";
    EXPECT_FALSE(check_new_project("App", parent).has_value());
}

TEST(NewProjectDisk, WritingCreatesTheFilesInTheProjectFolder) {
    const auto parent = test_folder();
    const auto written = write_new_project("My_App", parent);
    ASSERT_TRUE(written.has_value()) << written.error();
    for (const auto& file : new_project_files("My_App")) {
        EXPECT_EQ(read_file(parent / "My_App" / file.path), file.text) << file.path;
    }
}

TEST(NewProjectDisk, ParentThatIsAFileGivesTheError) {
    const auto parent = test_folder() / "file";
    std::ofstream(parent) << "a file\n";
    const auto written = write_new_project("App", parent);
    ASSERT_FALSE(written.has_value());
    EXPECT_FALSE(written.error().empty());
}

TEST(NewProjectDisk, FileThatCannotBeWrittenGivesTheErrorNamingIt) {
    const auto parent = test_folder();
    fs::create_directories(parent / "App" / "src" / "main.cpp");
    const auto written = write_new_project("App", parent);
    ASSERT_FALSE(written.has_value());
    EXPECT_NE(written.error().find("main.cpp"), std::string::npos) << written.error();
}
