#include <gtest/gtest.h>

#include <utility>
#include <vector>

#include <QModelIndex>
#include <QString>

#include "ai/transcript.h"
#include "ai/transcript_model.h"

using namespace agentic_cmake;
using ai::EntryKind;
using ai::Transcript;
using ai::TranscriptEntry;
using ai::TranscriptModel;

namespace {

Transcript prompt_reply_and_tool_call() {
    Transcript transcript;
    transcript.add({.kind = EntryKind::Prompt, .text = "Add main.cpp to app"});
    transcript.add({.kind = EntryKind::Reply, .text = "Done."});
    transcript.add({.kind = EntryKind::ToolCall, .text = R"({"target":"app"})", .tool_name = "add_source"});
    return transcript;
}

QString display_of(const TranscriptModel& model, int row) {
    return model.data(model.index(row), Qt::DisplayRole).toString();
}

EntryKind kind_of(const TranscriptModel& model, int row) {
    return model.data(model.index(row), TranscriptModel::KindRole).value<EntryKind>();
}

}  // namespace

TEST(TranscriptModel, HasOneRowPerEntryInOrderWithItsDisplayTextAndKind) {
    Transcript transcript = prompt_reply_and_tool_call();
    const TranscriptModel model{transcript};

    ASSERT_EQ(model.rowCount(), 3);
    const std::vector<EntryKind> kinds{EntryKind::Prompt, EntryKind::Reply, EntryKind::ToolCall};
    for (int row = 0; row < 3; ++row) {
        const auto& entry = transcript.entries()[static_cast<std::size_t>(row)];
        EXPECT_EQ(display_of(model, row).toStdString(), ai::display_text(entry));
        EXPECT_EQ(kind_of(model, row), kinds[static_cast<std::size_t>(row)]);
    }
    EXPECT_EQ(display_of(model, 0), QString{"Add main.cpp to app"});
    EXPECT_EQ(display_of(model, 2).toStdString(), R"(add_source({"target":"app"}))");
}

TEST(TranscriptModel, InsertsOneRowAtTheEndWhenAnEntryIsAdded) {
    Transcript transcript;
    transcript.add({.kind = EntryKind::Prompt, .text = "Add main.cpp to app"});
    transcript.add({.kind = EntryKind::Reply, .text = "Done."});
    const TranscriptModel model{transcript};
    std::vector<std::pair<int, int>> inserted;
    QObject::connect(&model, &TranscriptModel::rowsInserted,
                     [&](const QModelIndex&, int first, int last) { inserted.emplace_back(first, last); });

    transcript.add({.kind = EntryKind::ToolCall, .text = "{}", .tool_name = "list_targets"});

    EXPECT_EQ(inserted, (std::vector<std::pair<int, int>>{{2, 2}}));
    EXPECT_EQ(model.rowCount(), 3);
    EXPECT_EQ(kind_of(model, 2), EntryKind::ToolCall);
    EXPECT_EQ(display_of(model, 2).toStdString(), "list_targets({})");
}

TEST(TranscriptModel, IsResetToNoRowWhenTheTranscriptIsCleared) {
    Transcript transcript = prompt_reply_and_tool_call();
    const TranscriptModel model{transcript};
    int resets = 0;
    QObject::connect(&model, &TranscriptModel::modelReset, [&] { ++resets; });

    transcript.clear();

    EXPECT_EQ(resets, 1);
    EXPECT_EQ(model.rowCount(), 0);
}

// FIX1: the view styles a refused result as an error.
TEST(TranscriptModel, GivesWhetherAToolResultWasRefusedByItsOwnRole) {
    Transcript transcript;
    transcript.add({.kind = EntryKind::ToolResult, .text = "OK"});
    transcript.add({.kind = EntryKind::ToolResult, .text = "Unknown target", .refused = true});
    const TranscriptModel model{transcript};

    EXPECT_FALSE(model.data(model.index(0), TranscriptModel::RefusedRole).toBool());
    EXPECT_TRUE(model.data(model.index(1), TranscriptModel::RefusedRole).toBool());
}

// FIX1: a long result is shortened in the list; its tooltip holds the whole display text.
TEST(TranscriptModel, TooltipIsTheWholeDisplayText) {
    Transcript transcript = prompt_reply_and_tool_call();
    const TranscriptModel model{transcript};

    EXPECT_EQ(model.data(model.index(2), Qt::ToolTipRole).toString().toStdString(),
              R"(add_source({"target":"app"}))");
}
