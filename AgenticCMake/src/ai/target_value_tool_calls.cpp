#include <nlohmann/json.hpp>

#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "ai/ai_tool.h"
#include "ai/target_tool_helpers.h"
#include "ai/tool_arguments.h"
#include "model/pending_project.h"
#include "model/target_settings.h"
#include "tool/project_tools.h"
#include "tool/target_tools.h"

// The target tools on the declared values of a target.

namespace agentic_cmake::ai::target_tool_helpers {

namespace {

using model::SettingCategory;
using model::Visibility;
using nlohmann::json;
using tool::ProjectTools;

json category_property() { return choice<SettingCategory>("The category of the values of the target"); }
json index_property() { return integer("The index of the value in its category, from 0"); }

// The values of `remove_values`: objects with a category and an index.
Argument<std::vector<tool::ValueRef>> value_refs(const json& arguments) {
    const auto objects = objects_argument(arguments, "values");
    if (!objects) {
        return std::unexpected(objects.error());
    }
    std::vector<tool::ValueRef> refs;
    for (const auto& object : *objects) {
        const auto category = enum_argument<SettingCategory>(object, "category");
        const auto index = index_argument(object, "index");
        if (!category || !index) {
            return std::unexpected(!category ? category.error() : index.error());
        }
        refs.push_back({.category = *category, .index = *index});
    }
    return refs;
}

AiTool add_value_tool() {
    return make_tool(
        "add_value", "Adds a value at the end of a category of a target",
        {{"target", target_property()},
         {"category", category_property()},
         {"value", text("The value to add")},
         {"visibility", choice<Visibility>("The visibility keyword of the value; none when absent")}},
        {"target", "category", "value"}, [](ProjectTools& tools, const json& arguments) {
            return with_arguments(
                [&](const std::string& target, SettingCategory category, std::string value,
                    std::optional<Visibility> visibility) {
                    return tools.add_value(target, category, std::move(value), visibility.value_or(Visibility::None));
                },
                string_argument(arguments, "target"), enum_argument<SettingCategory>(arguments, "category"),
                string_argument(arguments, "value"), optional_enum_argument<Visibility>(arguments, "visibility"));
        });
}

AiTool remove_value_tool() {
    return make_tool(
        "remove_value", "Removes the value at an index of a category of a target",
        {{"target", target_property()}, {"category", category_property()}, {"index", index_property()}},
        {"target", "category", "index"}, [](ProjectTools& tools, const json& arguments) {
            return with_arguments(
                [&](const std::string& target, SettingCategory category, std::size_t index) {
                    return tools.remove_value(target, category, index);
                },
                string_argument(arguments, "target"), enum_argument<SettingCategory>(arguments, "category"),
                index_argument(arguments, "index"));
        });
}

AiTool remove_values_tool() {
    const json value = {{"type", "object"},
                        {"properties", {{"category", category_property()}, {"index", index_property()}}},
                        {"required", {"category", "index"}}};
    return make_tool(
        "remove_values", "Removes several values of a target as one edit, which one undo brings back",
        {{"target", target_property()},
         {"values", described({{"type", "array"}, {"items", value}}, "The values to remove")}},
        {"target", "values"}, [](ProjectTools& tools, const json& arguments) {
            return with_arguments(
                [&](const std::string& target, std::vector<tool::ValueRef> values) {
                    return tools.remove_values(target, std::move(values));
                },
                string_argument(arguments, "target"), value_refs(arguments));
        });
}

AiTool change_value_tool() {
    return make_tool(
        "change_value", "Changes the text of the value at an index of a category of a target",
        {{"target", target_property()},
         {"category", category_property()},
         {"index", index_property()},
         {"value", text("The new text of the value")}},
        {"target", "category", "index", "value"}, [](ProjectTools& tools, const json& arguments) {
            return with_arguments(
                [&](const std::string& target, SettingCategory category, std::size_t index, std::string value) {
                    return tools.change_value(target, category, index, std::move(value));
                },
                string_argument(arguments, "target"), enum_argument<SettingCategory>(arguments, "category"),
                index_argument(arguments, "index"), string_argument(arguments, "value"));
        });
}

AiTool change_visibility_tool() {
    return make_tool(
        "change_visibility", "Changes the visibility of the value at an index of a category of a target",
        {{"target", target_property()},
         {"category", category_property()},
         {"index", index_property()},
         {"visibility", choice<Visibility>("The new visibility keyword of the value")}},
        {"target", "category", "index", "visibility"}, [](ProjectTools& tools, const json& arguments) {
            return with_arguments(
                [&](const std::string& target, SettingCategory category, std::size_t index, Visibility visibility) {
                    return tools.change_visibility(target, category, index, visibility);
                },
                string_argument(arguments, "target"), enum_argument<SettingCategory>(arguments, "category"),
                index_argument(arguments, "index"), enum_argument<Visibility>(arguments, "visibility"));
        });
}

AiTool add_source_tool() {
    return make_tool(
        "add_source", "Adds a source file to a target",
        {{"target", target_property()},
         {"path", text("The path of the source, relative to the directory of the target")}},
        {"target", "path"}, [](ProjectTools& tools, const json& arguments) {
            return with_arguments(
                [&](const std::string& target, const std::string& path) { return tools.add_source(target, path); },
                string_argument(arguments, "target"), string_argument(arguments, "path"));
        });
}

// An empty `from` removes the reuse.
AiTool set_precompile_headers_reuse_tool() {
    return make_tool(
        "set_precompile_headers_reuse",
        "Makes a target reuse the precompiled headers of another target, or removes its reuse",
        {{"target", target_property()},
         {"from", text("The target whose precompiled headers are reused; empty to remove the reuse")}},
        {"target", "from"}, [](ProjectTools& tools, const json& arguments) {
            return with_arguments(
                [&](const std::string& target, const std::string& from) {
                    return from.empty() ? tools.remove_precompile_reuse(target)
                                        : tools.set_precompile_reuse(target, from);
                },
                string_argument(arguments, "target"), string_argument(arguments, "from"));
        });
}

}  // namespace

std::vector<AiTool> value_tools() {
    return {add_value_tool(),    remove_value_tool(),      remove_values_tool(),
            change_value_tool(), change_visibility_tool(), add_source_tool(),
            set_precompile_headers_reuse_tool()};
}

}  // namespace agentic_cmake::ai::target_tool_helpers
