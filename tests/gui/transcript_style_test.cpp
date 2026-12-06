#include <gtest/gtest.h>

#include <QString>

#include <set>

#include "ai/transcript.h"
#include "gui/transcript_style.h"

using namespace agentic_cmake;
using ai::EntryKind;
using gui::EntryStyle;
using gui::EntryTone;
using gui::entry_style;
using gui::shown_text;

// FIX1: each kind of entry has its own prefix, so that a prompt, a reply, a tool call, its result and an
// error read differently even with the same text.
TEST(TranscriptStyle, EachKindHasItsOwnPrefix) {
    std::set<QString> prefixes;
    for (const EntryKind kind : {EntryKind::Prompt, EntryKind::Reply, EntryKind::ToolCall, EntryKind::ToolResult,
                                 EntryKind::Error}) {
        const QString prefix = entry_style(kind, false).prefix;
        EXPECT_FALSE(prefix.isEmpty());
        prefixes.insert(prefix);
    }
    EXPECT_EQ(prefixes.size(), 5U);
}

// FIX1
TEST(TranscriptStyle, PromptIsBoldInTheNormalColor) {
    const EntryStyle style = entry_style(EntryKind::Prompt, false);
    EXPECT_EQ(style.prefix, QString{"You: "});
    EXPECT_EQ(style.tone, EntryTone::Normal);
    EXPECT_TRUE(style.bold);
    EXPECT_FALSE(style.monospace);
}

// FIX1
TEST(TranscriptStyle, ReplyIsPlainAndWhole) {
    const EntryStyle style = entry_style(EntryKind::Reply, false);
    EXPECT_EQ(style.prefix, QString{"AI: "});
    EXPECT_EQ(style.tone, EntryTone::Normal);
    EXPECT_FALSE(style.bold);
    EXPECT_EQ(style.max_length, 0);
}

// FIX1
TEST(TranscriptStyle, ErrorIsBoldInTheErrorColor) {
    const EntryStyle style = entry_style(EntryKind::Error, false);
    EXPECT_EQ(style.prefix, QString{"Error: "});
    EXPECT_EQ(style.tone, EntryTone::Error);
    EXPECT_TRUE(style.bold);
}

// FIX1
TEST(TranscriptStyle, ToolCallAndResultAreMutedMonospaceAndShortened) {
    for (const EntryKind kind : {EntryKind::ToolCall, EntryKind::ToolResult}) {
        const EntryStyle style = entry_style(kind, false);
        EXPECT_EQ(style.tone, EntryTone::Muted);
        EXPECT_TRUE(style.monospace);
        EXPECT_GT(style.max_length, 0);
    }
}

// FIX1
TEST(TranscriptStyle, RefusedResultIsInTheErrorColor) {
    EXPECT_EQ(entry_style(EntryKind::ToolResult, true).tone, EntryTone::Error);
}

// FIX1
TEST(TranscriptStyle, StoppedIsMutedItalicWithNoPrefix) {
    const EntryStyle style = entry_style(EntryKind::Stopped, false);
    EXPECT_TRUE(style.prefix.isEmpty());
    EXPECT_EQ(style.tone, EntryTone::Muted);
    EXPECT_TRUE(style.italic);
}

// FIX1
TEST(TranscriptShownText, IsThePrefixThenTheDisplayText) {
    EXPECT_EQ(shown_text(entry_style(EntryKind::Error, false), "HTTP 500"), QString{"Error: HTTP 500"});
}

// FIX1: a reply keeps its lines, which the view wraps.
TEST(TranscriptShownText, ReplyKeepsItsLines) {
    EXPECT_EQ(shown_text(entry_style(EntryKind::Reply, false), "Done.\nmain.cpp is in app."),
              QString{"AI: Done.\nmain.cpp is in app."});
}

// FIX1: a long JSON result fills a few lines at most, not the whole list.
TEST(TranscriptShownText, LongResultIsOneLineShortenedToTheMaximumLengthWithAnEllipsis) {
    const EntryStyle style = entry_style(EntryKind::ToolResult, false);
    const QString json = "{\n  \"name\": \"app\",\n  \"sources\": [" + QString{"\"a.cpp\","}.repeated(200) + "]\n}";

    const QString shown = shown_text(style, json);

    EXPECT_EQ(shown.size(), style.prefix.size() + style.max_length);
    EXPECT_TRUE(shown.startsWith(R"(Result: { "name": "app", "sources": ["a.cpp",)"));
    EXPECT_TRUE(shown.endsWith(QChar{0x2026}));
    EXPECT_FALSE(shown.contains('\n'));
}

// FIX1
TEST(TranscriptShownText, ShortResultIsWhole) {
    EXPECT_EQ(shown_text(entry_style(EntryKind::ToolResult, false), "OK"), QString{"Result: OK"});
}
