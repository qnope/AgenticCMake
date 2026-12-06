#include "ai/target_tool_calls.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "ai/ai_tool.h"
#include "ai/target_tool_helpers.h"
#include "ai/tool_arguments.h"
#include "model/pending_project.h"
#include "model/project.h"
#include "model/qt_auto.h"
#include "model/target_settings.h"
#include "tool/project_tools.h"

// The target tools on the targets themselves, their packages and their Qt switches.

namespace agentic_cmake::ai {

namespace {

using namespace target_tool_helpers;
using model::QtAuto;
using model::TargetType;
using model::Visibility;
using nlohmann::json;
using tool::ProjectTools;

json switch_property() { return choice<QtAuto>("The Qt switch: AUTOMOC, AUTOUIC or AUTORCC"); }

// The index of the directory of source path `path` in the pending project, refused with "Unknown directory <path>".
Argument<std::size_t> directory_index(const ProjectTools& tools, const Argument<std::string>& path) {
    if (!path) {
        return std::unexpected(path.error());
    }
    const auto pending = tools.project();
    if (!pending) {
        return std::unexpected(pending.error());
    }
    const auto& directories = pending->project.directories();
    const auto found = std::ranges::find(directories, *path, &model::Directory::source_path);
    if (found == directories.end()) {
        return std::unexpected("Unknown directory " + *path);
    }
    return static_cast<std::size_t>(found - directories.begin());
}

AiTool create_target_tool() {
    return make_tool(
        "create_target", "Creates a target in a directory of the project, or in a new subdirectory of it",
        {{"name", text("The name of the new target")},
         {"type", choice<TargetType>("The type of the new target")},
         {"directory", text("The source path of the directory, relative to the project root; . for the top level")},
         {"subdirectory", text("The name of a new subdirectory of the directory, which holds the target")}},
        {"name", "type", "directory"}, [](ProjectTools& tools, const json& arguments) {
            return with_arguments(
                [&](std::string name, TargetType type, std::size_t directory, std::optional<std::string> sub) {
                    return tools.create_target({.name = std::move(name),
                                                .type = type,
                                                .directory = directory,
                                                .subdirectory = std::move(sub)});
                },
                string_argument(arguments, "name"), enum_argument<TargetType>(arguments, "type"),
                directory_index(tools, string_argument(arguments, "directory")),
                optional_string_argument(arguments, "subdirectory"));
        });
}

AiTool delete_target_tool() {
    return make_tool("delete_target", "Deletes a target", {{"target", target_property()}}, {"target"},
                     [](ProjectTools& tools, const json& arguments) {
                         return with_arguments([&](const std::string& target) { return tools.delete_target(target); },
                                               string_argument(arguments, "target"));
                     });
}

AiTool rename_target_tool() {
    return make_tool(
        "rename_target", "Renames a target and the links to it",
        {{"target", target_property()}, {"new_name", text("The new name of the target")}}, {"target", "new_name"},
        [](ProjectTools& tools, const json& arguments) {
            return with_arguments(
                [&](const std::string& target, const std::string& name) { return tools.rename_target(target, name); },
                string_argument(arguments, "target"), string_argument(arguments, "new_name"));
        });
}

AiTool change_target_type_tool() {
    return make_tool(
        "change_target_type", "Changes the type of a target",
        {{"target", target_property()}, {"type", choice<TargetType>("The new type of the target")}}, {"target", "type"},
        [](ProjectTools& tools, const json& arguments) {
            return with_arguments(
                [&](const std::string& target, TargetType type) { return tools.change_target_type(target, type); },
                string_argument(arguments, "target"), enum_argument<TargetType>(arguments, "type"));
        });
}

AiTool link_package_tool() {
    return make_tool(
        "link_package", "Links a target to the imported target of a vcpkg package, added to vcpkg.json",
        {{"target", target_property()},
         {"port", text("The name of the vcpkg port")},
         {"find_package_name", text("The name given to find_package")},
         {"imported_target", text("The imported target to link, such as fmt::fmt")},
         {"visibility", choice<Visibility>("The visibility keyword of the link")}},
        {"target", "port", "find_package_name", "imported_target", "visibility"},
        [](ProjectTools& tools, const json& arguments) {
            return with_arguments(
                [&](const std::string& target, std::string port, std::string find_name, std::string imported,
                    Visibility visibility) {
                    return tools.link_package(target,
                                              {.port = std::move(port),
                                               .find_package_name = std::move(find_name),
                                               .imported_target = std::move(imported)},
                                              visibility);
                },
                string_argument(arguments, "target"), string_argument(arguments, "port"),
                string_argument(arguments, "find_package_name"), string_argument(arguments, "imported_target"),
                enum_argument<Visibility>(arguments, "visibility"));
        });
}

AiTool add_namespace_tool() {
    return make_tool("add_namespace", "Gives every library of the project an alias in a namespace",
                     {{"namespace", text("The namespace, such as Demo for the aliases Demo::<library>")}},
                     {"namespace"}, [](ProjectTools& tools, const json& arguments) {
                         return with_arguments([&](const std::string& ns) { return tools.add_namespace(ns); },
                                               string_argument(arguments, "namespace"));
                     });
}

AiTool link_qt_modules_tool() {
    return make_tool(
        "link_qt_modules", "Links a target to the Qt modules Qt6::<module>, as one edit",
        {{"target", target_property()},
         {"modules", described({{"type", "array"}, {"items", {{"type", "string"}}}}, "The modules, such as Widgets")},
         {"visibility", choice<Visibility>("The visibility keyword of the links")},
         {"add_to_vcpkg", boolean("Whether the vcpkg port of each module goes in vcpkg.json; false when absent")}},
        {"target", "modules", "visibility"}, [](ProjectTools& tools, const json& arguments) {
            return with_arguments(
                [&](const std::string& target, const std::vector<std::string>& modules, Visibility visibility,
                    std::optional<bool> add_to_vcpkg) {
                    return tools.link_qt_modules(target, modules, visibility, add_to_vcpkg.value_or(false));
                },
                string_argument(arguments, "target"), strings_argument(arguments, "modules"),
                enum_argument<Visibility>(arguments, "visibility"),
                optional_boolean_argument(arguments, "add_to_vcpkg"));
        });
}

AiTool set_target_auto_tool() {
    return make_tool(
        "set_target_auto", "Turns the AUTOMOC, AUTOUIC or AUTORCC switch of a target ON or OFF",
        {{"target", target_property()}, {"switch", switch_property()}, {"on", boolean("True for ON, false for OFF")}},
        {"target", "switch", "on"}, [](ProjectTools& tools, const json& arguments) {
            return with_arguments(
                [&](const std::string& target, QtAuto which, bool on) {
                    return tools.set_target_auto(target, which, on);
                },
                string_argument(arguments, "target"), enum_argument<QtAuto>(arguments, "switch"),
                boolean_argument(arguments, "on"));
        });
}

AiTool set_project_auto_tool() {
    return make_tool(
        "set_project_auto", "Turns the AUTOMOC, AUTOUIC or AUTORCC switch of the project ON or OFF",
        {{"switch", switch_property()}, {"on", boolean("True for ON, false for OFF")}}, {"switch", "on"},
        [](ProjectTools& tools, const json& arguments) {
            return with_arguments([&](QtAuto which, bool on) { return tools.set_project_auto(which, on); },
                                  enum_argument<QtAuto>(arguments, "switch"), boolean_argument(arguments, "on"));
        });
}

}  // namespace

std::vector<AiTool> target_ai_tools() {
    std::vector tools{create_target_tool(), delete_target_tool(), rename_target_tool(), change_target_type_tool()};
    std::ranges::move(value_tools(), std::back_inserter(tools));
    tools.insert(tools.end(), {link_package_tool(), add_namespace_tool(), link_qt_modules_tool(),
                               set_target_auto_tool(), set_project_auto_tool()});
    return tools;
}

}  // namespace agentic_cmake::ai
