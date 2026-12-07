#include "ai/read_tool_calls.h"

#include <nlohmann/json.hpp>

#include <array>
#include <cstddef>
#include <expected>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "ai/ai_tool.h"
#include "ai/condition_arguments.h"
#include "ai/tool_arguments.h"
#include "cmake/block_condition.h"
#include "presets/presets_file.h"
#include "tool/project_tools.h"

namespace agentic_cmake::ai {

namespace {

using nlohmann::json;

const json StringSchema = {{"type", "string"}};

json object_schema(json properties, json required) {
    return {{"type", "object"}, {"properties", std::move(properties)}, {"required", std::move(required)}};
}

// The text of `value` read by the tools, or the refusal of ProjectTools.
template <class T, class ToJson>
ToolResult json_text(const tool::ProjectTools::Result<T>& value, ToJson to_json) {
    if (!value) {
        return std::unexpected(value.error());
    }
    return to_json(*value).dump();
}

json condition_or_null(const std::optional<cmake::BlockCondition>& condition) {
    return condition ? block_condition_json(*condition) : json(nullptr);
}

json directories_json(const model::Project& project) {
    auto result = json::array();
    for (const auto& directory : project.directories()) {
        result.push_back({{"path", directory.source_path},
                          {"condition", condition_or_null(directory.condition)},
                          {"condition_editable", directory.condition_editable}});
    }
    return result;
}

json targets_json(const model::Project& project) {
    auto result = json::array();
    for (const auto& target : project.targets()) {
        result.push_back({{"name", target.name},
                          {"type", enum_text(target.type)},
                          {"directory", project.directories().at(target.directory).source_path}});
    }
    return result;
}

json options_json(const model::Project& project) {
    auto result = json::array();
    for (const auto& option : project.options()) {
        result.push_back({{"name", option.name},
                          {"help", option.help},
                          {"default_on", option.default_on},
                          {"editable", option.editable}});
    }
    return result;
}

json disk_moves_json(const std::vector<model::DiskMove>& moves) {
    auto result = json::array();
    for (const auto& move : moves) {
        result.push_back({{"kind", move.kind == model::MoveKind::File ? "file" : "folder"},
                          {"from", move.from},
                          {"to", move.to}});
    }
    return result;
}

// The JSON objects are filled field by field: an initializer list copies each of its values.
json project_json(const model::PendingProject& pending) {
    const auto& project = pending.project;
    json result = json::object();
    result["name"] = project.name();
    result["source_folder"] = pending.source_folder.generic_string();
    result["directories"] = directories_json(project);
    result["targets"] = targets_json(project);
    result["options"] = options_json(project);
    result["changed_targets"] = pending.changed_targets;
    result["changed_directories"] = pending.changed_directories;
    result["sources_to_create"] = pending.sources_to_create;
    result["disk_moves"] = disk_moves_json(pending.disk_moves);
    result["warnings"] = pending.warnings;
    return result;
}

json chains_json(const std::vector<cmake::ChainConditions>& chains) {
    auto result = json::array();
    for (const auto& chain : chains) {
        auto branches = json::array();
        for (const auto& condition : chain) {
            branches.push_back(condition_or_null(condition));
        }
        result.push_back(std::move(branches));
    }
    return result;
}

json values_json(const std::vector<model::SettingValue>& values) {
    auto result = json::array();
    for (std::size_t index = 0; index < values.size(); ++index) {
        const auto& value = values[index];
        result.push_back(
            {{"index", index},
             {"value", value.value},
             {"visibility", enum_text(value.visibility)},
             {"branch", value.branch ? json{{"chain", value.branch->chain}, {"branch", value.branch->branch}}
                                     : json(nullptr)},
             {"configuration", value.configuration ? configuration_term_json(*value.configuration) : json(nullptr)}});
    }
    return result;
}

json settings_json(const model::TargetSettings& declared) {
    using enum model::SettingCategory;
    const std::array<std::pair<model::SettingCategory, const std::vector<model::SettingValue>*>, 8> categories{{
        {Sources, &declared.sources},
        {IncludeDirectories, &declared.include_directories},
        {CompileDefinitions, &declared.compile_definitions},
        {CompileOptions, &declared.compile_options},
        {CompileFeatures, &declared.compile_features},
        {Links, &declared.links},
        {Aliases, &declared.aliases},
        {PrecompileHeaders, &declared.precompile_headers},
    }};
    json result = json::object();
    for (const auto& [category, values] : categories) {
        result[enum_text(category)] = values_json(*values);
    }
    return result;
}

json target_json(const model::Target& target) {
    json result = json::object();
    result["name"] = target.name;
    result["type"] = enum_text(target.type);
    result["chains"] = chains_json(target.chains);
    result["settings"] = settings_json(target.declared);
    const auto& reuse = target.declared.precompile_reuse;
    result["precompile_reuse"] = reuse.empty() ? json(nullptr) : json(reuse.front().value);
    return result;
}

json variables_json(const std::vector<tool::VariableEntry>& variables) {
    auto result = json::array();
    for (const auto& [entry, pending] : variables) {
        result.push_back({{"name", entry.name}, {"type", entry.type}, {"value", entry.value}, {"pending", pending}});
    }
    return result;
}

json preset_names_json(const tool::PresetNames& names) {
    json result = json::object();
    for (const auto& [kind, kind_names] : names) {
        result[enum_text(kind)] = kind_names;
    }
    return result;
}

ToolResult read_state(tool::ProjectTools& tools, const json&) {
    const auto state = tools.state();
    return json{{"loaded", state.loaded},
                {"read_only", state.read_only},
                {"source_folder", state.source_folder.generic_string()},
                {"target_edits_pending", state.target_edits_pending},
                {"variable_values_pending", state.variable_values_pending},
                {"undo_text", state.undo_text},
                {"redo_text", state.redo_text}}
        .dump();
}

ToolResult read_project(tool::ProjectTools& tools, const json&) { return json_text(tools.project(), project_json); }

ToolResult read_target(tool::ProjectTools& tools, const json& arguments) {
    const auto name = string_argument(arguments, "name");
    if (!name) {
        return std::unexpected(name.error());
    }
    return json_text(tools.target(*name), target_json);
}

ToolResult read_variables(tool::ProjectTools& tools, const json&) {
    return json_text(tools.variables(), variables_json);
}

ToolResult read_presets(tool::ProjectTools& tools, const json&) {
    return json_text(tools.presets(), preset_names_json);
}

ToolResult read_preset(tool::ProjectTools& tools, const json& arguments) {
    const auto kind = enum_argument<presets::PresetKind>(arguments, "kind");
    const auto name = string_argument(arguments, "name");
    if (!kind || !name) {
        return std::unexpected(!kind ? kind.error() : name.error());
    }
    const auto preset = tools.preset(*kind, *name);
    if (!preset) {
        return std::unexpected(preset.error());
    }
    return preset->dump();
}

AiTool no_argument_tool(std::string name, std::string description, ToolFunction call) {
    return {.definition = {.name = std::move(name),
                           .description = std::move(description),
                           .parameters = object_schema(json::object(), json::array())},
            .call = std::move(call)};
}

}  // namespace

std::vector<AiTool> read_ai_tools() {
    return {
        no_argument_tool("read_state",
                         "Gives the state of the app: whether a project is loaded and read-only, its source folder, "
                         "whether target edits or variable values are pending, and the texts of the next undo and redo.",
                         read_state),
        no_argument_tool("read_project",
                         "Gives the project with its pending edits: its name, source folder, directories with their "
                         "conditions, targets, declared options, and the pending changes and warnings.",
                         read_project),
        AiTool{.definition = {.name = "read_target",
                              .description = "Gives a target: its type, its if() chains and, per category, each "
                                             "declared value with its index, visibility, branch and configuration, "
                                             "and the target whose precompiled headers it reuses (precompile_reuse, "
                                             "null when none).",
                              .parameters = object_schema({{"name", StringSchema}}, {"name"})},
               .call = read_target},
        no_argument_tool("read_variables",
                         "Gives each cache variable in the order of the cache, with its type, its value (the pending "
                         "one when it has one) and whether it is pending.",
                         read_variables),
        no_argument_tool("read_presets", "Gives the names of the presets of each kind.", read_presets),
        AiTool{.definition = {.name = "read_preset",
                              .description = "Gives the JSON object of a preset as its file writes it.",
                              .parameters = object_schema(
                                  {{"kind", enum_schema<presets::PresetKind>()}, {"name", StringSchema}},
                                  {"kind", "name"})},
               .call = read_preset},
    };
}

}  // namespace agentic_cmake::ai
