#include "ai/transcript.h"

#include <QCoreApplication>
#include <QString>

#include <utility>

namespace agentic_cmake::ai {

namespace {

std::string translated(const char* text) {
    return QCoreApplication::translate("Transcript", text).toStdString();
}

}  // namespace

std::string display_text(const TranscriptEntry& entry) {
    switch (entry.kind) {
        case EntryKind::ToolCall:
            return entry.tool_name + "(" + entry.text + ")";
        case EntryKind::ToolResult:
            return entry.refused ? translated("Refused: ") + entry.text : entry.text;
        case EntryKind::Stopped:
            return translated("Stopped");
        case EntryKind::Prompt:
        case EntryKind::Reply:
        case EntryKind::Error:
            return entry.text;
    }
    return entry.text;
}

void Transcript::add(TranscriptEntry entry) {
    entries_.push_back(std::move(entry));
    for (const EntryAddedListener& listener : entry_added_listeners_) {
        listener(entries_.back());
    }
}

void Transcript::clear() {
    entries_.clear();
    for (const ClearedListener& listener : cleared_listeners_) {
        listener();
    }
}

const std::vector<TranscriptEntry>& Transcript::entries() const {
    return entries_;
}

void Transcript::on_entry_added(EntryAddedListener listener) {
    entry_added_listeners_.push_back(std::move(listener));
}

void Transcript::on_cleared(ClearedListener listener) {
    cleared_listeners_.push_back(std::move(listener));
}

}  // namespace agentic_cmake::ai
