#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "ai/transcript.h"

using namespace agentic_cmake;
using ai::EntryKind;
using ai::Transcript;
using ai::TranscriptEntry;

namespace {

Transcript transcript_of_each_kind() {
    Transcript transcript;
    transcript.add({.kind = EntryKind::Prompt, .text = "Add main.cpp to app"});
    transcript.add({.kind = EntryKind::ToolCall,
                    .text = R"({"target":"app","path":"main.cpp"})",
                    .tool_name = "add_source"});
    transcript.add({.kind = EntryKind::ToolResult, .text = "Target app not found", .refused = true});
    transcript.add({.kind = EntryKind::Reply, .text = "I could not add it."});
    transcript.add({.kind = EntryKind::Error, .text = "Network error"});
    transcript.add({.kind = EntryKind::Stopped});
    return transcript;
}

std::vector<std::string> display_texts(const Transcript& transcript) {
    std::vector<std::string> texts;
    for (const TranscriptEntry& entry : transcript.entries()) {
        texts.push_back(ai::display_text(entry));
    }
    return texts;
}

}  // namespace

TEST(Transcript, KeepsTheEntriesInOrderWithTheirKindAndText) {
    const Transcript transcript = transcript_of_each_kind();

    std::vector<EntryKind> kinds;
    std::vector<std::string> texts;
    for (const TranscriptEntry& entry : transcript.entries()) {
        kinds.push_back(entry.kind);
        texts.push_back(entry.text);
    }

    EXPECT_EQ(kinds, (std::vector{EntryKind::Prompt, EntryKind::ToolCall, EntryKind::ToolResult,
                                  EntryKind::Reply, EntryKind::Error, EntryKind::Stopped}));
    EXPECT_EQ(texts, (std::vector<std::string>{"Add main.cpp to app",
                                               R"({"target":"app","path":"main.cpp"})",
                                               "Target app not found", "I could not add it.",
                                               "Network error", ""}));
}

TEST(Transcript, ClearLeavesNoEntry) {
    Transcript transcript = transcript_of_each_kind();

    transcript.clear();

    EXPECT_TRUE(transcript.entries().empty());
}

TEST(Transcript, ToolCallShowsTheToolNameAndItsArguments) {
    const TranscriptEntry entry{.kind = EntryKind::ToolCall,
                                .text = R"({"target":"app","path":"main.cpp"})",
                                .tool_name = "add_source"};

    EXPECT_EQ(ai::display_text(entry), R"(add_source({"target":"app","path":"main.cpp"}))");
}

TEST(Transcript, DoneToolResultShowsTheResult) {
    const TranscriptEntry entry{.kind = EntryKind::ToolResult, .text = "Source main.cpp added"};

    EXPECT_EQ(ai::display_text(entry), "Source main.cpp added");
}

TEST(Transcript, RefusedToolResultStartsWithRefused) {
    const TranscriptEntry entry{
        .kind = EntryKind::ToolResult, .text = "Target app not found", .refused = true};

    EXPECT_EQ(ai::display_text(entry), "Refused: Target app not found");
}

TEST(Transcript, StoppedShowsStopped) {
    EXPECT_EQ(ai::display_text({.kind = EntryKind::Stopped}), "Stopped");
}

TEST(Transcript, PromptReplyAndErrorShowTheirText) {
    EXPECT_EQ(ai::display_text({.kind = EntryKind::Prompt, .text = "Add a target"}),
              "Add a target");
    EXPECT_EQ(ai::display_text({.kind = EntryKind::Reply, .text = "Done"}), "Done");
    EXPECT_EQ(ai::display_text({.kind = EntryKind::Error, .text = "Network error"}),
              "Network error");
}

TEST(Transcript, PromptToolCallRefusedResultAndStopShowTheirDisplayTexts) {
    Transcript transcript;
    transcript.add({.kind = EntryKind::Prompt, .text = "Add main.cpp to app"});
    transcript.add({.kind = EntryKind::ToolCall,
                    .text = R"({"target":"app","path":"main.cpp"})",
                    .tool_name = "add_source"});
    transcript.add({.kind = EntryKind::ToolResult, .text = "Target app not found", .refused = true});
    transcript.add({.kind = EntryKind::Stopped});

    EXPECT_EQ(display_texts(transcript),
              (std::vector<std::string>{"Add main.cpp to app",
                                        R"(add_source({"target":"app","path":"main.cpp"}))",
                                        "Refused: Target app not found", "Stopped"}));

    transcript.clear();

    EXPECT_TRUE(transcript.entries().empty());
}

TEST(Transcript, ListenersHearEachEntryAddedAndEachClear) {
    Transcript transcript;
    std::vector<TranscriptEntry> added;
    int clears = 0;
    transcript.on_entry_added([&](const TranscriptEntry& entry) { added.push_back(entry); });
    transcript.on_cleared([&] { ++clears; });

    transcript.add({.kind = EntryKind::Prompt, .text = "Add a target"});
    transcript.add({.kind = EntryKind::Reply, .text = "Done"});
    transcript.clear();

    EXPECT_EQ(added, (std::vector<TranscriptEntry>{{.kind = EntryKind::Prompt, .text = "Add a target"},
                                                   {.kind = EntryKind::Reply, .text = "Done"}}));
    EXPECT_EQ(clears, 1);
}
