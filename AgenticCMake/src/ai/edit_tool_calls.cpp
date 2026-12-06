#include "ai/edit_tool_calls.h"

#include <nlohmann/json.hpp>

#include <string>
#include <utility>

#include "ai/ai_tool.h"
#include "ai/tool_arguments.h"
#include "tool/project_tools.h"

namespace agentic_cmake::ai {

namespace {

using Done = tool::ProjectTools::Done;
using Method = Done (tool::ProjectTools::*)();

ToolResult result_of(const Done& done) {
    return done.transform([] { return std::string{"OK"}; });
}

nlohmann::json no_argument() {
    return {{"type", "object"}, {"properties", nlohmann::json::object()}, {"required", nlohmann::json::array()}};
}

// A tool with no argument that calls `method` of ProjectTools.
AiTool method_tool(std::string name, std::string description, Method method) {
    return AiTool{.definition = {.name = std::move(name),
                                 .description = std::move(description),
                                 .parameters = no_argument()},
                  .call = [method](tool::ProjectTools& tools, const nlohmann::json&) {
                      return result_of((tools.*method)());
                  }};
}

AiTool set_variable_tool() {
    return AiTool{
        .definition = {.name = "set_variable",
                       .description = "Sets the pending value of a cache variable; configure_variables configures "
                                      "the project with it.",
                       .parameters = {{"type", "object"},
                                      {"properties",
                                       {{"name", {{"type", "string"}, {"description", "The name of the variable"}}},
                                        {"value", {{"type", "string"}, {"description", "Its new value"}}}}},
                                      {"required", {"name", "value"}}}},
        .call = [](tool::ProjectTools& tools, const nlohmann::json& arguments) -> ToolResult {
            const auto name = string_argument(arguments, "name");
            const auto value = string_argument(arguments, "value");
            if (!name || !value) {
                return std::unexpected{name ? value.error() : name.error()};
            }
            return result_of(tools.set_variable(*name, *value));
        }};
}

}  // namespace

std::vector<AiTool> edit_ai_tools() {
    using tool::ProjectTools;
    return {
        method_tool("apply",
                    "Writes the pending edits of the targets into the CMakeLists.txt files and configures the project "
                    "again. Call it only when the user asked to apply the edits.",
                    &ProjectTools::apply),
        method_tool("cancel", "Undoes the pending edits of the targets, made since the last apply.",
                    &ProjectTools::cancel),
        method_tool("undo", "Undoes the last edit, whatever its kind.", &ProjectTools::undo),
        method_tool("redo", "Redoes the last undone edit.", &ProjectTools::redo),
        set_variable_tool(),
        method_tool("configure_variables",
                    "Configures the project with the pending values of the cache variables. Call it only when the "
                    "user asked to configure the project.",
                    &ProjectTools::configure_variables),
        method_tool("discard_variables", "Drops the pending values of the cache variables.",
                    &ProjectTools::discard_variables),
        method_tool("cancel_variables",
                    "Undoes the edits of the cache variables made since the last configure, then drops the values "
                    "still pending.",
                    &ProjectTools::cancel_variables),
    };
}

}  // namespace agentic_cmake::ai
