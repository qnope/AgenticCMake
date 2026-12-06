#include <gtest/gtest.h>

#include <QString>

#include <vector>

#include "../ai/prompt_session_fixture.h"
#include "ai/transcript.h"
#include "gui/prompt_panel.h"

using namespace agentic_cmake;
using namespace agentic_cmake::gui;
using namespace agentic_cmake::prompt_session_fixture;

// B102
TEST(PromptButtons, NotRunningWithTextEnablesSendAndDisablesStop) {
    EXPECT_EQ(prompt_buttons(false, "x"), (PromptButtons{.send = true, .stop = false}));
}

// B102
TEST(PromptButtons, TextSurroundedByWhiteSpaceEnablesSend) {
    EXPECT_TRUE(prompt_buttons(false, "  add main.cpp to app\n").send);
}

// B103
TEST(PromptButtons, EmptyInputDisablesSend) {
    EXPECT_EQ(prompt_buttons(false, ""), (PromptButtons{.send = false, .stop = false}));
}

// B103
TEST(PromptButtons, WhiteSpaceOnlyInputDisablesSend) {
    EXPECT_EQ(prompt_buttons(false, " \t\n "), (PromptButtons{.send = false, .stop = false}));
}

// B104
TEST(PromptButtons, RunningDisablesSendAndEnablesStop) {
    EXPECT_EQ(prompt_buttons(true, "x"), (PromptButtons{.send = false, .stop = true}));
}

// B105
TEST(PromptSendKey, CtrlReturnSends) {
    EXPECT_TRUE(is_send_key(Qt::Key_Return, Qt::ControlModifier));
    EXPECT_TRUE(is_send_key(Qt::Key_Enter, Qt::ControlModifier | Qt::KeypadModifier));
}

// B105, FIX1: on macOS, Qt::MetaModifier is the physical Control key, which the placeholder names.
TEST(PromptSendKey, PhysicalControlReturnOfAMacSends) {
    EXPECT_TRUE(is_send_key(Qt::Key_Return, Qt::MetaModifier));
    EXPECT_TRUE(is_send_key(Qt::Key_Enter, Qt::MetaModifier | Qt::KeypadModifier));
    EXPECT_FALSE(is_send_key(Qt::Key_Return, Qt::MetaModifier | Qt::ShiftModifier));
}

// B105
TEST(PromptSendKey, ReturnAloneOrOtherKeysDoNotSend) {
    EXPECT_FALSE(is_send_key(Qt::Key_Return, Qt::NoModifier));
    EXPECT_FALSE(is_send_key(Qt::Key_Return, Qt::ShiftModifier));
    EXPECT_FALSE(is_send_key(Qt::Key_A, Qt::ControlModifier));
}

// The actions build a prompt session on the 42 tools of the catalog: labelled slow.
using PromptPanelActions = PromptSessionTest;

// B105, A1
TEST_F(PromptPanelActions, SendGivesTheTextToTheSessionAndEmptiesTheInput) {
    script({text_reply("Done")});

    EXPECT_EQ(send_input(session, "add main.cpp to app"), InputAfter::Clear);

    ASSERT_FALSE(session.transcript().entries().empty());
    EXPECT_EQ(session.transcript().entries()[0],
              (ai::TranscriptEntry{.kind = ai::EntryKind::Prompt, .text = "add main.cpp to app"}));
}

// B105, B103
TEST_F(PromptPanelActions, SendOfWhiteSpaceSendsNothingAndKeepsTheInput) {
    EXPECT_EQ(send_input(session, "  \n"), InputAfter::Keep);

    EXPECT_TRUE(session.transcript().entries().empty());
    EXPECT_TRUE(made_with.empty());
}

// B105, B104
TEST_F(PromptPanelActions, SendWhileAPromptRunsKeepsTheInput) {
    provider->hold_replies();
    send_input(session, "first");

    EXPECT_EQ(send_input(session, "second"), InputAfter::Keep);

    EXPECT_EQ(provider->requests().size(), 1U);
}

// B105, A1
TEST_F(PromptPanelActions, ThePromptSentIsRunningUntilItsReply) {
    provider->hold_replies();

    send_input(session, "add main.cpp to app");

    EXPECT_TRUE(session.running());
}

// B105
TEST_F(PromptPanelActions, StopStopsTheSession) {
    provider->hold_replies();
    send_input(session, "add main.cpp to app");

    EXPECT_EQ(stop_prompt(session), InputAfter::Keep);

    EXPECT_FALSE(session.running());
}

// B105
TEST_F(PromptPanelActions, NewConversationStartsANewOne) {
    script({text_reply("Hello")});
    send_input(session, "Hi");

    EXPECT_EQ(start_new_conversation(session), InputAfter::Keep);

    EXPECT_TRUE(session.transcript().entries().empty());
}
