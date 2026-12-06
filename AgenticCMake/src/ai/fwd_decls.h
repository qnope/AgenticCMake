#pragma once

#include <cstdint>
#include <expected>
#include <functional>
#include <string>

// The types of ai/, declared without their definitions.

namespace agentic_cmake::ai {

// T2 Provider base and mock
enum class Role;
struct ToolCall;
struct ChatMessage;
struct ToolDefinition;
struct ChatRequest;
struct ChatReply;
using ChatResult = std::expected<ChatReply, std::string>;
using ReplyCallback = std::function<void(ChatResult)>;
using RequestId = std::uint64_t;
class LargeLanguageModelProvider;
class MockProvider;

// T3 OpenAI format

// T4 Tool arguments
struct AiTool;
enum class BlockKind;
// The result text of a tool call, or the message of its refusal.
using ToolResult = std::expected<std::string, std::string>;

// T5 Tool runner
class ToolRunner;

// T6 Transcript
enum class EntryKind;
struct TranscriptEntry;
class Transcript;

// T7 OpenAI provider
class OpenAiProvider;
}  // namespace agentic_cmake::ai
class QNetworkAccessManager;
class QNetworkReply;
namespace agentic_cmake::ai {

// T8 Condition arguments
}  // namespace agentic_cmake::ai
namespace agentic_cmake::cmake {
struct ConfigurationTerm;
}  // namespace agentic_cmake::cmake
namespace agentic_cmake::ai {

// T9 Target tools

// T10 Option tools

// T11 Move tools

// T12 Edit and variable tools

// T13 Preset tools

// T14 Agent loop

// T15 Transcript model
class TranscriptModel;

// T16 Condition tools

// T17 Read tools

// T18 Tool catalog
class ToolCatalog;

// T19 Prompt session
class PromptSession;

}  // namespace agentic_cmake::ai
