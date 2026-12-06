#include <gtest/gtest.h>

#include <QAbstractItemModel>
#include <QString>

#include <expected>
#include <string>
#include <vector>

#include "ai/chat.h"
#include "ai/prompt_session.h"
#include "ai/system_prompt.h"
#include "ai/transcript.h"
#include "ai/transcript_model.h"
#include "model/pending_project.h"
#include "prompt_session_fixture.h"
#include "settings/provider_config.h"
#include "tool/fwd_decls.h"

using namespace agentic_cmake;
using namespace agentic_cmake::prompt_session_fixture;

namespace {

std::vector<std::string> sources_of_app(const tool::ProjectTools& tools) {
    std::vector<std::string> sources;
    for (const auto& source : tools.target("app").value().declared.sources) {
        sources.push_back(source.value);
    }
    return sources;
}

std::vector<QString> rows(const QAbstractItemModel& model) {
    std::vector<QString> texts;
    for (int row = 0; row < model.rowCount(); ++row) {
        texts.push_back(model.data(model.index(row, 0)).toString());
    }
    return texts;
}

}  // namespace

// B97
TEST_F(PromptSessionTest, APromptMakesTheProviderWithTheConfigurationOfTheEnvironment) {
    script({text_reply("Hello")});

    EXPECT_TRUE(session.send_prompt("Hi"));

    EXPECT_EQ(made_with, (std::vector<settings::ProviderConfig>{Config}));
}

// B97
TEST_F(PromptSessionTest, TheProviderGetsTheSystemPromptThePromptAndTheToolsOfTheCatalog) {
    script({text_reply("Hello")});

    session.send_prompt("Hi");

    ASSERT_EQ(provider->requests().size(), 1U);
    const auto& request = provider->requests()[0];
    EXPECT_EQ(request.messages,
              (std::vector<ai::ChatMessage>{{.role = ai::Role::System, .content = ai::system_prompt()},
                                            {.role = ai::Role::User, .content = "Hi"}}));
    EXPECT_EQ(request.tools, catalog().definitions());
}

// B98
TEST_F(PromptSessionTest, AMissingVariableMakesNoProviderAndAddsAnError) {
    variables.erase("AGENTIC_CMAKE_API_MODEL");
    const auto refusal = settings::read_provider_config([this](std::string_view name) { return variable(name); });
    ASSERT_FALSE(refusal.has_value());

    session.send_prompt("Hi");

    EXPECT_TRUE(made_with.empty());
    EXPECT_EQ(session.transcript().entries(),
              (std::vector<ai::TranscriptEntry>{{.kind = ai::EntryKind::Prompt, .text = "Hi"},
                                                {.kind = ai::EntryKind::Error, .text = refusal.error()}}));
}

// B99, A1
TEST_F(PromptSessionTest, AReplyCallingAddSourceAddsTheSourceToThePendingProject) {
    load();
    script({calls_reply({tool_call("1", "add_source", AddOtherSource)}), text_reply("Done")});

    session.send_prompt("Add other.cpp to app");

    EXPECT_EQ(sources_of_app(tools), (std::vector<std::string>{"main.cpp", "other.cpp"}));
}

// B99, A1
TEST_F(PromptSessionTest, OneUndoRemovesTheSourceAddedByTheModel) {
    load();
    script({calls_reply({tool_call("1", "add_source", AddOtherSource)}), text_reply("Done")});
    session.send_prompt("Add other.cpp to app");

    ASSERT_TRUE(tools.undo().has_value());

    EXPECT_EQ(sources_of_app(tools), (std::vector<std::string>{"main.cpp"}));
}

// A1
TEST_F(PromptSessionTest, TheTranscriptModelShowsThePromptTheCallItsResultAndTheText) {
    load();
    script({calls_reply({tool_call("1", "add_source", AddOtherSource)}), text_reply("Done")});

    session.send_prompt("Add other.cpp to app");

    EXPECT_EQ(rows(session.transcript_model()),
              (std::vector<QString>{"Add other.cpp to app", QString::fromStdString("add_source(" + AddOtherSource + ")"),
                                    "OK", "Done"}));
}

// B100
TEST_F(PromptSessionTest, AProjectOpenedStartsANewConversation) {
    script({text_reply("Hello"), text_reply("Again")});
    session.send_prompt("Hi");

    session.load_ended(tool::LoadKind::Open, {});
    session.send_prompt("Next");

    EXPECT_EQ(session.transcript().entries(),
              (std::vector<ai::TranscriptEntry>{{.kind = ai::EntryKind::Prompt, .text = "Next"},
                                                {.kind = ai::EntryKind::Reply, .text = "Again"}}));
    ASSERT_EQ(provider->requests().size(), 2U);
    EXPECT_EQ(provider->requests()[1].messages.size(), 2U);
}

// B100
TEST_F(PromptSessionTest, AProjectConfiguredAgainKeepsTheConversation) {
    script({text_reply("Hello")});
    session.send_prompt("Hi");

    session.load_ended(tool::LoadKind::Reconfigure, {});

    EXPECT_EQ(session.transcript().entries(),
              (std::vector<ai::TranscriptEntry>{{.kind = ai::EntryKind::Prompt, .text = "Hi"},
                                                {.kind = ai::EntryKind::Reply, .text = "Hello"}}));
}
