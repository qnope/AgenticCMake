#pragma once

#include <functional>
#include <string>
#include <vector>

#include "ai/fwd_decls.h"

// What the conversation shows to the user: the prompts, the replies, the tool calls and their
// results, the errors and the stops, in order.

namespace agentic_cmake::ai {

enum class EntryKind { Prompt, Reply, ToolCall, ToolResult, Error, Stopped };

// One entry of the transcript. text is the prompt, the reply, the error message, the arguments of
// a tool call (the JSON text of the model) or the result of a tool; a Stopped entry has no text.
struct TranscriptEntry {
    EntryKind kind = EntryKind::Prompt;
    std::string text{};
    std::string tool_name{};  // ToolCall only
    bool refused = false;     // ToolResult only

    bool operator==(const TranscriptEntry&) const = default;
};

// The text the user sees for the entry: `name(arguments)` for a tool call, the result for a tool
// result, preceded by the translation of `Refused: ` when it was refused, and the translation of
// `Stopped` for a stop.
std::string display_text(const TranscriptEntry& entry);

class Transcript {
public:
    using EntryAddedListener = std::function<void(const TranscriptEntry&)>;
    using ClearedListener = std::function<void()>;

    void add(TranscriptEntry entry);
    void clear();
    const std::vector<TranscriptEntry>& entries() const;

    // Each listener is called after each entry added, or after each clear.
    void on_entry_added(EntryAddedListener listener);
    void on_cleared(ClearedListener listener);

private:
    std::vector<TranscriptEntry> entries_;
    std::vector<EntryAddedListener> entry_added_listeners_;
    std::vector<ClearedListener> cleared_listeners_;
};

}  // namespace agentic_cmake::ai
