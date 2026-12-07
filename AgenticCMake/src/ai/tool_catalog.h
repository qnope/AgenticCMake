#pragma once

#include <string_view>
#include <vector>

#include "ai/ai_tool.h"
#include "ai/chat.h"
#include "ai/fwd_decls.h"
#include "tool/fwd_decls.h"

// The catalog of the 43 tools the model may call: the target, condition, option, move, edit and variable, preset
// and read tools.

namespace agentic_cmake::ai {

class ToolCatalog {
public:
    // Builds the 43 tools and their JSON schemas once.
    ToolCatalog();

    // The definitions of the 43 tools, sent to the model.
    [[nodiscard]] const std::vector<ToolDefinition>& definitions() const { return definitions_; }

    // Calls the tool `name` with the arguments text the model wrote (call_tool of ai_tool.h); the refusal
    // `Unknown tool <name>` when the catalog has no such tool.
    [[nodiscard]] ToolResult call(std::string_view name, tool::ProjectTools& tools,
                                  std::string_view arguments) const;

private:
    std::vector<AiTool> tools_;
    std::vector<ToolDefinition> definitions_;
};

}  // namespace agentic_cmake::ai
