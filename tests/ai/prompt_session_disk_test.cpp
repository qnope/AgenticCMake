#include <gtest/gtest.h>

#include <expected>
#include <filesystem>
#include <fstream>
#include <string>

#include "../tool/project_tools_test_helpers.h"
#include "temp_folder.h"
#include "ai/chat.h"
#include "prompt_session_fixture.h"
#include "tool/fwd_decls.h"

using namespace agentic_cmake;
using namespace agentic_cmake::prompt_session_fixture;

namespace {

namespace fs = std::filesystem;

// The folder of the test, named after it, with the sample project on disk.
fs::path sample_folder() {
    const auto* info = ::testing::UnitTest::GetInstance()->current_test_info();
    const auto folder = agentic_cmake::tests::process_temp_folder() / "prompt_session_test" / info->name();
    fs::remove_all(folder);
    fs::create_directories(folder);
    std::ofstream{folder / "CMakeLists.txt"} << tool::project_tools_test::SampleCMakeLists;
    std::ofstream{folder / "main.cpp"} << "int main() {}\n";
    std::ofstream{folder / "other.cpp"} << "\n";
    return folder;
}

ai::ChatMessage tool_message(const std::string& content) {
    return ai::ChatMessage{.role = ai::Role::Tool, .content = content, .tool_call_id = "2"};
}

class PromptSessionDisk : public PromptSessionTest {
protected:
    // A prompt whose reply adds a source, then applies it.
    void prompt_add_then_apply() {
        load(sample_folder());
        script({calls_reply({tool_call("1", "add_source", AddOtherSource),
                             tool_call("2", "apply", "{}")}),
                text_reply("Applied")});
        session.send_prompt("Add other.cpp to app and apply");
    }
};

}  // namespace

// B101
TEST_F(PromptSessionDisk, AnApplySendsTheNextRequestOnlyWhenTheLoadEnded) {
    prompt_add_then_apply();

    EXPECT_EQ(reconfigures, 1);
    EXPECT_EQ(provider->requests().size(), 1U);

    session.load_ended(tool::LoadKind::Reconfigure, {});

    ASSERT_EQ(provider->requests().size(), 2U);
    EXPECT_EQ(provider->requests()[1].messages.back(), tool_message("OK"));
}

// B101
TEST_F(PromptSessionDisk, AnApplyWhoseLoadFailedSendsTheErrorOfTheLoad) {
    prompt_add_then_apply();

    session.load_ended(tool::LoadKind::Reconfigure, std::unexpected{std::string{"CMake Error at CMakeLists.txt:4"}});

    ASSERT_EQ(provider->requests().size(), 2U);
    EXPECT_EQ(provider->requests()[1].messages.back(), tool_message("Error: CMake Error at CMakeLists.txt:4"));
}
