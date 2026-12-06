#include "ai/option_tool_calls.h"

#include <nlohmann/json.hpp>

#include <expected>
#include <string>
#include <utility>

#include "ai/ai_tool.h"
#include "ai/tool_arguments.h"
#include "cmake/option_edit.h"
#include "tool/project_tools.h"

namespace agentic_cmake::ai {

namespace {

using nlohmann::json;

const json StringSchema = {{"type", "string"}};
const json BooleanSchema = {{"type", "boolean"}};

json object_schema(json properties, json required) {
    return {{"type", "object"}, {"properties", std::move(properties)}, {"required", std::move(required)}};
}

ToolResult result_of(const tool::ProjectTools::Done& done) {
    if (!done) {
        return std::unexpected(done.error());
    }
    return "OK";
}

ToolResult create_option(tool::ProjectTools& tools, const json& arguments) {
    const auto name = string_argument(arguments, "name");
    const auto help = string_argument(arguments, "help");
    const auto default_on = optional_boolean_argument(arguments, "default_on");
    if (!name || !help || !default_on) {
        return std::unexpected(!name ? name.error() : !help ? help.error() : default_on.error());
    }
    return result_of(tools.create_option({.name = *name, .help = *help, .default_on = default_on->value_or(false)}));
}

ToolResult edit_option(tool::ProjectTools& tools, const json& arguments) {
    const auto name = string_argument(arguments, "name");
    const auto new_name = optional_string_argument(arguments, "new_name");
    const auto help = string_argument(arguments, "help");
    const auto default_on = boolean_argument(arguments, "default_on");
    if (!name || !new_name || !help || !default_on) {
        return std::unexpected(!name       ? name.error()
                               : !new_name ? new_name.error()
                               : !help     ? help.error()
                                           : default_on.error());
    }
    const cmake::OptionCall option{.name = new_name->value_or(*name), .help = *help, .default_on = *default_on};
    return result_of(tools.edit_option(*name, option));
}

ToolResult delete_option(tool::ProjectTools& tools, const json& arguments) {
    const auto name = string_argument(arguments, "name");
    if (!name) {
        return std::unexpected(name.error());
    }
    return result_of(tools.delete_option(*name));
}

}  // namespace

std::vector<AiTool> option_ai_tools() {
    return {
        AiTool{.definition = {.name = "create_option",
                              .description = "Declares a new option() switch in the project, OFF unless default_on.",
                              .parameters = object_schema({{"name", StringSchema},
                                                           {"help", StringSchema},
                                                           {"default_on", BooleanSchema}},
                                                          {"name", "help"})},
               .call = create_option},
        AiTool{.definition = {.name = "edit_option",
                              .description = "Changes the help and the default of a declared option, and renames it "
                                             "to new_name when given.",
                              .parameters = object_schema({{"name", StringSchema},
                                                           {"new_name", StringSchema},
                                                           {"help", StringSchema},
                                                           {"default_on", BooleanSchema}},
                                                          {"name", "help", "default_on"})},
               .call = edit_option},
        AiTool{.definition = {.name = "delete_option",
                              .description = "Removes a declared option and its term from every condition.",
                              .parameters = object_schema({{"name", StringSchema}}, {"name"})},
               .call = delete_option},
    };
}

}  // namespace agentic_cmake::ai
