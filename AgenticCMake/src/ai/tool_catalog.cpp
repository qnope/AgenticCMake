#include "ai/tool_catalog.h"

#include <algorithm>
#include <expected>
#include <string>

#include "ai/condition_tool_calls.h"
#include "ai/edit_tool_calls.h"
#include "ai/move_tool_calls.h"
#include "ai/option_tool_calls.h"
#include "ai/preset_tool_calls.h"
#include "ai/read_tool_calls.h"
#include "ai/target_tool_calls.h"

namespace agentic_cmake::ai {

namespace {

std::vector<AiTool> all_tools() {
    std::vector<AiTool> all;
    for (auto group : {target_ai_tools(), condition_ai_tools(), option_ai_tools(), move_ai_tools(), edit_ai_tools(),
                       preset_ai_tools(), read_ai_tools()}) {
        all.insert(all.end(), std::make_move_iterator(group.begin()), std::make_move_iterator(group.end()));
    }
    return all;
}

}  // namespace

ToolCatalog::ToolCatalog() : tools_{all_tools()} {
    definitions_.reserve(tools_.size());
    for (const auto& tool : tools_) {
        definitions_.push_back(tool.definition);
    }
}

ToolResult ToolCatalog::call(std::string_view name, tool::ProjectTools& tools, std::string_view arguments) const {
    const auto found = std::ranges::find(tools_, name, [](const AiTool& tool) { return tool.definition.name; });
    if (found == tools_.end()) {
        return std::unexpected("Unknown tool " + std::string{name});
    }
    return call_tool(*found, tools, arguments);
}

}  // namespace agentic_cmake::ai
