#include "ai/move_tool_calls.h"

#include <nlohmann/json.hpp>

#include <expected>
#include <string>
#include <utility>

#include "ai/ai_tool.h"
#include "ai/tool_arguments.h"
#include "tool/project_tools.h"

namespace agentic_cmake::ai {

namespace {

using nlohmann::json;

// The JSON schema of an object whose two string properties are both required.
json two_strings_schema(const std::string& first, const std::string& first_description, const std::string& second,
                        const std::string& second_description) {
    return {{"type", "object"},
            {"properties",
             {{first, {{"type", "string"}, {"description", first_description}}},
              {second, {{"type", "string"}, {"description", second_description}}}}},
            {"required", {first, second}}};
}

ToolResult done(const tool::ProjectTools::Done& result) {
    if (!result) {
        return std::unexpected{result.error()};
    }
    return "OK";
}

// The call of a tool that gives its string arguments `first` and `second` to the ProjectTools method `move`.
template <class Move>
ToolFunction two_strings_call(std::string first, std::string second, Move move) {
    return [first = std::move(first), second = std::move(second), move](tool::ProjectTools& tools,
                                                                        const json& arguments) -> ToolResult {
        const auto first_value = string_argument(arguments, first);
        if (!first_value) {
            return std::unexpected{first_value.error()};
        }
        const auto second_value = string_argument(arguments, second);
        if (!second_value) {
            return std::unexpected{second_value.error()};
        }
        return done((tools.*move)(*first_value, *second_value));
    };
}

constexpr auto FolderDescription = "A directory path of the project, relative to its source folder (. for the "
                                   "top-level folder)";

AiTool move_target_tool() {
    return {.definition = {.name = "move_target",
                           .description = "Moves a target to another folder of the project, as a drop of the target "
                                          "on the folder in the project tree: its files move with it. The move is "
                                          "pending, written on disk only by apply.",
                           .parameters = two_strings_schema("target", "The name of the target", "folder",
                                                            FolderDescription)},
            .call = two_strings_call("target", "folder", &tool::ProjectTools::move_target)};
}

AiTool move_folder_tool() {
    return {.definition = {.name = "move_folder",
                           .description = "Moves a folder of the project under a new parent folder, as a drop of the "
                                          "folder in the project tree: its targets and files move with it. The move "
                                          "is pending, written on disk only by apply.",
                           .parameters = two_strings_schema("folder", FolderDescription, "new_parent",
                                                            FolderDescription)},
            .call = two_strings_call("folder", "new_parent", &tool::ProjectTools::move_folder)};
}

}  // namespace

std::vector<AiTool> move_ai_tools() {
    return {move_target_tool(), move_folder_tool()};
}

}  // namespace agentic_cmake::ai
