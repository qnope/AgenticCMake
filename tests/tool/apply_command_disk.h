#pragma once

#include <gtest/gtest.h>

#include <expected>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <utility>

#include "temp_folder.h"
#include "model/pending_project.h"
#include "model/project.h"
#include "tool/apply_command.h"
#include "tool/command_stack.h"
#include "tool/edit_commands.h"

// The text of a file; empty when it does not exist.
inline std::string text_of(const std::filesystem::path& file) {
    std::ifstream stream{file};
    std::ostringstream text;
    text << stream.rdbuf();
    return text.str();
}

// The fixture of the tests of Apply on disk (suite `ApplyCommandDisk`, shared by several test files): a folder
// named after the test, a session on a project written in it, and a fake reconfigure.
class ApplyCommandDisk : public ::testing::Test {
public:
    using Files = std::map<std::string, std::string>;

    // Writes `files` in the folder of the test and starts the session on `project` in it.
    void start(const Files& files, const agentic_cmake::model::Project& project) {
        for (const auto& [path, text] : files) {
            std::filesystem::create_directories((folder / path).parent_path());
            std::ofstream{folder / path} << text;
        }
        session = std::make_unique<agentic_cmake::tool::EditSession>(
            stack, agentic_cmake::model::PendingProject{.source_folder = folder, .project = project});
    }

    // A fake reconfigure: counts its calls and gives `reconfigure_result`.
    agentic_cmake::tool::Reconfigure reconfigure() {
        return [this]() -> std::expected<void, std::string> {
            ++reconfigures;
            return reconfigure_result;
        };
    }

    void push(std::string text, const agentic_cmake::tool::EditSession::Edit& edit) {
        const auto pushed = session->push_edit(std::move(text), edit);
        ASSERT_TRUE(pushed.has_value()) << pushed.error();
    }

    std::filesystem::path folder = empty_test_folder();
    agentic_cmake::tool::CommandStack stack;
    std::unique_ptr<agentic_cmake::tool::EditSession> session;
    int reconfigures = 0;
    std::expected<void, std::string> reconfigure_result{};

private:
    static std::filesystem::path empty_test_folder() {
        const auto* info = ::testing::UnitTest::GetInstance()->current_test_info();
        const auto folder =
            agentic_cmake::tests::process_temp_folder() / "apply_command_test" / info->name();
        std::filesystem::remove_all(folder);
        std::filesystem::create_directories(folder);
        return folder;
    }
};
