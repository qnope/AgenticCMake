#include "ai/preset_tool_calls.h"

#include <nlohmann/json.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "ai/ai_tool.h"
#include "ai/tool_arguments.h"
#include "presets/cache_variable_edit.h"
#include "presets/preset_edits.h"
#include "presets/presets_file.h"
#include "tool/project_tools.h"

namespace agentic_cmake::ai {

namespace {

using nlohmann::json;
using presets::PresetKind;
using Done = tool::ProjectTools::Done;

ToolResult ok_or_refusal(const Done& done) {
    if (!done) {
        return std::unexpected(done.error());
    }
    return "OK";
}

// The refusal of the first argument that has one, in the order given.
template <class... Arguments>
std::optional<std::string> first_refusal(const Arguments&... arguments) {
    std::optional<std::string> refusal;
    const auto keep_first = [&refusal](const auto& argument) {
        if (!refusal && !argument) {
            refusal = argument.error();
        }
    };
    (keep_first(arguments), ...);
    return refusal;
}

const json StringSchema = {{"type", "string"}};

json object_schema(json properties, json required) {
    return {{"type", "object"}, {"properties", std::move(properties)}, {"required", std::move(required)}};
}

// A tool on the preset `name` of `kind`: add_preset or remove_preset.
AiTool preset_tool(std::string name, std::string description,
                   Done (tool::ProjectTools::*edit)(PresetKind, std::string_view)) {
    return {.definition = {.name = std::move(name),
                           .description = std::move(description),
                           .parameters = object_schema({{"kind", enum_schema<PresetKind>()}, {"name", StringSchema}},
                                                       {"kind", "name"})},
            .call = [edit](tool::ProjectTools& tools, const json& arguments) -> ToolResult {
                const auto kind = enum_argument<PresetKind>(arguments, "kind");
                const auto preset = string_argument(arguments, "name");
                if (const auto refusal = first_refusal(kind, preset)) {
                    return std::unexpected(*refusal);
                }
                return ok_or_refusal((tools.*edit)(*kind, *preset));
            }};
}

ToolResult rename_preset(tool::ProjectTools& tools, const json& arguments) {
    const auto kind = enum_argument<PresetKind>(arguments, "kind");
    const auto old_name = string_argument(arguments, "old_name");
    const auto new_name = string_argument(arguments, "new_name");
    if (const auto refusal = first_refusal(kind, old_name, new_name)) {
        return std::unexpected(*refusal);
    }
    return ok_or_refusal(tools.rename_preset(*kind, *old_name, *new_name));
}

AiTool rename_preset_tool() {
    return {.definition = {.name = "rename_preset",
                           .description = "Renames the preset `old_name` of `kind` to `new_name`.",
                           .parameters = object_schema({{"kind", enum_schema<PresetKind>()},
                                                        {"old_name", StringSchema},
                                                        {"new_name", StringSchema}},
                                                       {"kind", "old_name", "new_name"})},
            .call = rename_preset};
}

// The `value` of set_preset_field: any JSON value, so its schema has no type; absent, the field is removed. The
// arguments are a json and the presets an ordered_json: an optional<json> would convert to one null value.
std::optional<presets::Json> optional_value(const json& arguments) {
    const auto found = arguments.find("value");
    if (found == arguments.end()) {
        return std::nullopt;
    }
    return presets::Json(*found);
}

ToolResult set_preset_field(tool::ProjectTools& tools, const json& arguments) {
    const auto kind = enum_argument<PresetKind>(arguments, "kind");
    const auto preset = string_argument(arguments, "preset");
    const auto path = strings_argument(arguments, "path");
    if (const auto refusal = first_refusal(kind, preset, path)) {
        return std::unexpected(*refusal);
    }
    return ok_or_refusal(tools.set_preset_field(
        {.kind = *kind, .preset = *preset, .path = *path, .value = optional_value(arguments)}));
}

AiTool set_preset_field_tool() {
    return {.definition = {.name = "set_preset_field",
                           .description = "Sets the field at `path` (the keys from the preset object, such as "
                                          "[\"binaryDir\"] or [\"environment\", \"CC\"]) of the preset `preset` of "
                                          "`kind` to `value`, any JSON value; without `value`, removes the field.",
                           .parameters = object_schema({{"kind", enum_schema<PresetKind>()},
                                                        {"preset", StringSchema},
                                                        {"path", {{"type", "array"}, {"items", StringSchema}}},
                                                        {"value", {{"description", "Any JSON value"}}}},
                                                       {"kind", "preset", "path"})},
            .call = set_preset_field};
}

ToolResult set_preset_cache_variable(tool::ProjectTools& tools, const json& arguments) {
    const auto preset = string_argument(arguments, "preset");
    const auto name = string_argument(arguments, "name");
    const auto value = string_argument(arguments, "value");
    const auto type = optional_string_argument(arguments, "type");
    const auto old_name = optional_string_argument(arguments, "old_name");
    if (const auto refusal = first_refusal(preset, name, value, type, old_name)) {
        return std::unexpected(*refusal);
    }
    return ok_or_refusal(tools.set_preset_cache_variable(
        {.preset = *preset,
         .old_name = old_name->value_or(""),
         .variable = {.name = *name, .type = *type, .value = *value}}));
}

AiTool set_preset_cache_variable_tool() {
    return {.definition = {.name = "set_preset_cache_variable",
                           .description = "Sets the cache variable `name` of the configure preset `preset` to "
                                          "`value`, with an optional CMake `type` (BOOL, STRING, PATH, ...); renames "
                                          "the variable `old_name` when it is given and differs from `name`.",
                           .parameters = object_schema({{"preset", StringSchema},
                                                        {"name", StringSchema},
                                                        {"value", StringSchema},
                                                        {"type", StringSchema},
                                                        {"old_name", StringSchema}},
                                                       {"preset", "name", "value"})},
            .call = set_preset_cache_variable};
}

ToolResult remove_preset_cache_variable(tool::ProjectTools& tools, const json& arguments) {
    const auto preset = string_argument(arguments, "preset");
    const auto name = string_argument(arguments, "name");
    if (const auto refusal = first_refusal(preset, name)) {
        return std::unexpected(*refusal);
    }
    return ok_or_refusal(tools.remove_preset_cache_variable(*preset, *name));
}

AiTool remove_preset_cache_variable_tool() {
    return {.definition = {.name = "remove_preset_cache_variable",
                           .description = "Removes the cache variable `name` of the configure preset `preset`.",
                           .parameters = object_schema({{"preset", StringSchema}, {"name", StringSchema}},
                                                       {"preset", "name"})},
            .call = remove_preset_cache_variable};
}

}  // namespace

std::vector<AiTool> preset_ai_tools() {
    return {preset_tool("add_preset", "Adds a preset `name` of `kind` to CMakePresets.json.",
                        &tool::ProjectTools::add_preset),
            rename_preset_tool(),
            preset_tool("remove_preset", "Removes the preset `name` of `kind` from CMakePresets.json.",
                        &tool::ProjectTools::remove_preset),
            set_preset_field_tool(),
            set_preset_cache_variable_tool(),
            remove_preset_cache_variable_tool()};
}

}  // namespace agentic_cmake::ai
