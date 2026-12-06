#include "ai/condition_tool_calls.h"

#include <nlohmann/json.hpp>

#include <cstddef>
#include <expected>
#include <optional>
#include <string>
#include <utility>

#include "ai/ai_tool.h"
#include "ai/condition_arguments.h"
#include "ai/tool_arguments.h"
#include "cmake/block_condition.h"
#include "model/pending_project.h"
#include "tool/condition_edits.h"
#include "tool/project_tools.h"

namespace agentic_cmake::ai {

namespace {

using nlohmann::json;

ToolResult result_of(const tool::ProjectTools::Done& done) {
    if (!done) {
        return std::unexpected(done.error());
    }
    return "OK";
}

// The block of the arguments of set_condition: `new` needs a `condition`, `branch` a `chain` and maybe a
// `condition`, `none` neither.
Argument<tool::BlockRequest> block_request(const json& arguments) {
    const auto kind = enum_argument<BlockKind>(arguments, "block");
    const auto condition = optional_condition_argument(arguments, "condition");
    if (!kind || !condition) {
        return std::unexpected(!kind ? kind.error() : condition.error());
    }
    switch (*kind) {
    case BlockKind::None:
        return tool::NoBlock{};
    case BlockKind::New:
        if (!condition->has_value()) {
            return std::unexpected(std::string{"Missing argument condition"});
        }
        return tool::NewBlock{.condition = **condition};
    case BlockKind::Branch:
        break;
    }
    const auto chain = integer_argument(arguments, "chain");
    if (!chain) {
        return std::unexpected(chain.error());
    }
    return tool::ChainBranchRequest{.chain = static_cast<std::size_t>(*chain), .condition = *condition};
}

ToolResult set_condition(tool::ProjectTools& tools, const json& arguments) {
    const auto target = string_argument(arguments, "target");
    const auto category = enum_argument<model::SettingCategory>(arguments, "category");
    const auto index = integer_argument(arguments, "index");
    const auto block = block_request(arguments);
    const auto configuration = optional_configuration_argument(arguments, "configuration");
    if (!target || !category || !index || !block || !configuration) {
        return std::unexpected(!target     ? target.error()
                               : !category ? category.error()
                               : !index    ? index.error()
                               : !block    ? block.error()
                                           : configuration.error());
    }
    return result_of(tools.set_condition(*target, *category, static_cast<std::size_t>(*index),
                                         {.block = *block, .configuration = *configuration}));
}

ToolResult set_directory_condition(tool::ProjectTools& tools, const json& arguments) {
    const auto directory = string_argument(arguments, "directory");
    const auto condition = optional_condition_argument(arguments, "condition");
    if (!directory || !condition) {
        return std::unexpected(!directory ? directory.error() : condition.error());
    }
    return result_of(tools.set_directory_condition(*directory, *condition));
}

json object_schema(json properties, json required) {
    return {{"type", "object"}, {"properties", std::move(properties)}, {"required", std::move(required)}};
}

json described(json schema, const char* description) {
    schema["description"] = description;
    return schema;
}

json set_condition_schema() {
    const json integer = {{"type", "integer"}};
    return object_schema(
        {{"target", {{"type", "string"}}},
         {"category", enum_schema<model::SettingCategory>()},
         {"index", described(integer, "The index of the declared value in its category, as read_target gives it")},
         {"block", described(enum_schema<BlockKind>(), "none: unconditional; new: a new if() block with condition; "
                                                       "branch: a branch of the chain `chain`")},
         {"condition", described(block_condition_schema(), "The condition of a new block or of an elseif; a "
                                                           "branch without condition is the else of the chain")},
         {"chain", described(integer, "The index of a chain of the target, as read_target gives it")},
         {"configuration", described(configuration_term_schema(), "The configuration term of the value; none "
                                                                  "when absent")}},
        {"target", "category", "index", "block"});
}

}  // namespace

std::vector<AiTool> condition_ai_tools() {
    return {
        AiTool{.definition = {.name = "set_condition",
                              .description = "Puts the declared value at index of a category of a target in a block: "
                                             "unconditional, a new if() block, or a branch of an existing chain, "
                                             "with an optional configuration term.",
                              .parameters = set_condition_schema()},
               .call = set_condition},
        AiTool{.definition = {.name = "set_directory_condition",
                              .description = "Puts the add_subdirectory call of a directory of the project under a "
                                             "condition, or makes it unconditional when condition is absent.",
                              .parameters = object_schema(
                                  {{"directory", described({{"type", "string"}}, "A directory path of the project, "
                                                                                 "relative to its source folder")},
                                   {"condition", block_condition_schema()}},
                                  {"directory"})},
               .call = set_directory_condition},
    };
}

}  // namespace agentic_cmake::ai
