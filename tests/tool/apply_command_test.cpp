#include <gtest/gtest.h>

#include <expected>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <utility>

#include "tool/apply_command.h"
#include "tool/command_stack.h"
#include "tool/edit_commands.h"
#include "tool/project_edits.h"

using namespace agentic_cmake::model;
using namespace agentic_cmake::tool;

namespace {

using Files = std::map<std::string, std::string>;

const Files SampleFiles{
    {"CMakeLists.txt", "cmake_minimum_required(VERSION 4.5)\n"
                       "project(demo LANGUAGES CXX)\n"
                       "\n"
                       "add_subdirectory(app)\n"},
    {"app/CMakeLists.txt", "add_executable(app)\n"
                           "target_sources(app PRIVATE main.cpp)\n"},
    {"vcpkg.json", "{\n  \"dependencies\": []\n}\n"},
};

const LinkedPackage Fmt{.port = "fmt", .find_package_name = "fmt", .imported_target = "fmt::fmt"};

// The project of SampleFiles: `app` in `app/`.
Project sample_project() {
    Target app{.name = "app",
               .type = TargetType::Executable,
               .directory = 1,
               .definition_file = "app/CMakeLists.txt",
               .definition_line = 1,
               .editable = true};
    app.declared.sources = {{.value = "main.cpp",
                             .visibility = Visibility::Private,
                             .call = {.file = "app/CMakeLists.txt", .line = 2}}};
    return Project{{Directory{.source_path = ".", .subdirectories = {1}},
                    Directory{.source_path = "app", .parent = 0, .targets = {"app"}}},
                   {app}};
}

// The folder of the test, named after it, holding SampleFiles.
std::filesystem::path test_folder() {
    const auto* info = ::testing::UnitTest::GetInstance()->current_test_info();
    const auto folder = std::filesystem::temp_directory_path() / "agentic_cmake_apply_command_test" / info->name();
    std::filesystem::remove_all(folder);
    for (const auto& [path, text] : SampleFiles) {
        std::filesystem::create_directories((folder / path).parent_path());
        std::ofstream{folder / path} << text;
    }
    return folder;
}

std::string text_of(const std::filesystem::path& file) {
    std::ifstream stream{file};
    std::ostringstream text;
    text << stream.rdbuf();
    return text.str();
}

EditSession::Edit add_source_to_app(std::string path) {
    return [path = std::move(path)](const PendingProject& pending) { return add_source(pending, "app", path); };
}

EditSession::Edit link_fmt() {
    return [](const PendingProject& pending) { return link_package(pending, "app", Fmt, Visibility::Private); };
}

class ApplyCommandDisk : public ::testing::Test {
protected:
    // A fake reconfigure: counts its calls and gives `reconfigure_result`.
    Reconfigure reconfigure() {
        return [this]() -> std::expected<void, std::string> {
            ++reconfigures;
            return reconfigure_result;
        };
    }

    void push(std::string text, const EditSession::Edit& edit) {
        const auto pushed = session.push_edit(std::move(text), edit);
        ASSERT_TRUE(pushed.has_value()) << pushed.error();
    }

    // Adds the missing source gen/new.cpp to `app` and links fmt.
    void edit_app() {
        push("Add gen/new.cpp", add_source_to_app("gen/new.cpp"));
        push("Link fmt", link_fmt());
    }

    void expect_sample_files() {
        for (const auto& [path, text] : SampleFiles) {
            EXPECT_EQ(text_of(folder / path), text) << path;
        }
    }

    std::filesystem::path folder = test_folder();
    CommandStack stack;
    EditSession session{stack, PendingProject{.source_folder = folder, .project = sample_project()}};
    int reconfigures = 0;
    std::expected<void, std::string> reconfigure_result{};
};

}  // namespace

TEST_F(ApplyCommandDisk, ApplyWritesTheNewTextsAndReconfiguresOnce) {
    edit_app();

    const auto applied = apply_edits(session, reconfigure());

    ASSERT_TRUE(applied.has_value()) << applied.error();
    EXPECT_EQ(text_of(folder / "app/CMakeLists.txt"), "add_executable(app)\n"
                                                      "target_sources(app\n"
                                                      "    PRIVATE\n"
                                                      "        main.cpp\n"
                                                      "        gen/new.cpp\n"
                                                      ")\n"
                                                      "target_link_libraries(app PRIVATE fmt::fmt)\n");
    EXPECT_TRUE(text_of(folder / "CMakeLists.txt").contains("find_package(fmt CONFIG REQUIRED)"));
    EXPECT_TRUE(text_of(folder / "vcpkg.json").contains("\"fmt\""));
    EXPECT_TRUE(std::filesystem::is_regular_file(folder / "app/gen/new.cpp"));
    EXPECT_EQ(reconfigures, 1);
    EXPECT_EQ(stack.undo_text(), "Apply");
    EXPECT_TRUE(session.pending().changed_targets.empty());
    EXPECT_FALSE(session.has_pending_edits());
}

TEST_F(ApplyCommandDisk, UndoOfApplyWritesBackTheOldTextsDeletesTheCreatedFilesAndReconfigures) {
    edit_app();
    ASSERT_TRUE(apply_edits(session, reconfigure()).has_value());

    stack.undo();

    expect_sample_files();
    EXPECT_FALSE(std::filesystem::exists(folder / "app/gen/new.cpp"));
    EXPECT_FALSE(std::filesystem::exists(folder / "app/gen"));
    EXPECT_EQ(reconfigures, 2);
    EXPECT_TRUE(session.pending().changed_targets.contains("app"));
    EXPECT_TRUE(session.has_pending_edits());
    EXPECT_EQ(stack.undo_text(), "Link fmt");
}

TEST_F(ApplyCommandDisk, UndoOfApplyKeepsACreatedDirectoryThatIsNotEmpty) {
    edit_app();
    ASSERT_TRUE(apply_edits(session, reconfigure()).has_value());
    std::ofstream{folder / "app/gen/other.cpp"} << "int other;\n";

    stack.undo();

    EXPECT_FALSE(std::filesystem::exists(folder / "app/gen/new.cpp"));
    EXPECT_TRUE(std::filesystem::exists(folder / "app/gen/other.cpp"));
}

TEST_F(ApplyCommandDisk, RedoOfApplyWritesTheNewTextsAgain) {
    edit_app();
    ASSERT_TRUE(apply_edits(session, reconfigure()).has_value());
    const auto applied_text = text_of(folder / "app/CMakeLists.txt");
    stack.undo();

    stack.redo();

    EXPECT_EQ(text_of(folder / "app/CMakeLists.txt"), applied_text);
    EXPECT_TRUE(std::filesystem::is_regular_file(folder / "app/gen/new.cpp"));
    EXPECT_EQ(reconfigures, 3);
    EXPECT_FALSE(session.has_pending_edits());
}

TEST_F(ApplyCommandDisk, CancelUndoesOnlyTheEditsSinceTheLastApply) {
    push("Link fmt", link_fmt());
    ASSERT_TRUE(apply_edits(session, reconfigure()).has_value());
    push("Add gen/new.cpp", add_source_to_app("gen/new.cpp"));

    session.cancel();

    EXPECT_EQ(stack.undo_text(), "Apply");
    EXPECT_EQ(stack.redo_text(), "Add gen/new.cpp");
    EXPECT_FALSE(session.has_pending_edits());
    EXPECT_TRUE(text_of(folder / "CMakeLists.txt").contains("find_package(fmt"));
    EXPECT_EQ(reconfigures, 1);
}

TEST_F(ApplyCommandDisk, AFileThatCannotBeWrittenPushesNothingAndChangesNoFile) {
    // app/blocker is a file: app/blocker/x.cpp cannot be created; app/CMakeLists.txt and app/a_dir/new.cpp come
    // before it.
    std::ofstream{folder / "app/blocker"} << "";
    push("Add a_dir/new.cpp", add_source_to_app("a_dir/new.cpp"));
    push("Add blocker/x.cpp", add_source_to_app("blocker/x.cpp"));
    push("Link fmt", link_fmt());

    const auto applied = apply_edits(session, reconfigure());

    ASSERT_FALSE(applied.has_value());
    EXPECT_FALSE(applied.error().empty());
    expect_sample_files();
    EXPECT_FALSE(std::filesystem::exists(folder / "app/a_dir"));
    EXPECT_EQ(stack.undo_text(), "Link fmt");
    EXPECT_TRUE(session.has_pending_edits());
    EXPECT_EQ(reconfigures, 0);
}

TEST_F(ApplyCommandDisk, AFailingReconfigureKeepsTheFilesWrittenAndTheCommand) {
    edit_app();
    reconfigure_result = std::unexpected{std::string{"cmake failed"}};

    const auto applied = apply_edits(session, reconfigure());

    ASSERT_FALSE(applied.has_value());
    EXPECT_EQ(applied.error(), "cmake failed");
    EXPECT_TRUE(std::filesystem::is_regular_file(folder / "app/gen/new.cpp"));
    EXPECT_TRUE(text_of(folder / "app/CMakeLists.txt").contains("gen/new.cpp"));
    EXPECT_EQ(stack.undo_text(), "Apply");
}
