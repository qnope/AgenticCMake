// The target, option and preset tools of ProjectTools: each one checks that the project is editable, then
// forwards to TargetTools, OptionTools or PresetTools.
#include <filesystem>
#include <fstream>
#include <iterator>
#include <system_error>
#include <utility>

#include "tool/project_tools.h"

namespace agentic_cmake::tool {

FolderReader disk_folder_reader(const std::filesystem::path& source_folder) {
    return [source_folder](const std::string& folder) {
        const auto path = source_folder / folder;
        FolderContent content;
        std::error_code error;
        for (std::filesystem::directory_iterator entries{path, error}, end; !error && entries != end;
             entries.increment(error)) {
            content.entries.push_back(entries->path().filename().generic_string());
        }
        std::ifstream stream{path / "CMakeLists.txt", std::ios::binary};
        content.cmake_lists.assign(std::istreambuf_iterator<char>{stream}, std::istreambuf_iterator<char>{});
        return content;
    };
}

ProjectTools::Result<TargetTools> ProjectTools::target_tools() {
    return check_editable().transform([this] { return TargetTools{*editing_.session()}; });
}

ProjectTools::Result<OptionTools> ProjectTools::option_tools() {
    return check_editable().transform([this] { return OptionTools{*editing_.session()}; });
}

ProjectTools::Result<PresetTools*> ProjectTools::preset_tools() {
    return check_editable().transform([this] { return preset_tools_.get(); });
}

ProjectTools::Done ProjectTools::create_target(const NewTarget& request) {
    return target_tools().and_then([&](TargetTools tools) { return tools.create_target(request); });
}

ProjectTools::Done ProjectTools::delete_target(std::string_view target) {
    return target_tools().and_then([&](TargetTools tools) { return tools.delete_target(target); });
}

ProjectTools::Done ProjectTools::rename_target(std::string_view target, const std::string& new_name) {
    return target_tools().and_then([&](TargetTools tools) { return tools.rename_target(target, new_name); });
}

ProjectTools::Done ProjectTools::change_target_type(std::string_view target, TargetType type) {
    return target_tools().and_then([&](TargetTools tools) { return tools.change_target_type(target, type); });
}

ProjectTools::Done ProjectTools::add_value(std::string_view target, SettingCategory category, std::string value,
                                           Visibility visibility) {
    return target_tools().and_then([&](TargetTools tools) {
        return tools.add_value(target, category, std::move(value), visibility);
    });
}

ProjectTools::Done ProjectTools::remove_value(std::string_view target, SettingCategory category, std::size_t index) {
    return target_tools().and_then([&](TargetTools tools) { return tools.remove_value(target, category, index); });
}

ProjectTools::Done ProjectTools::remove_values(std::string_view target, std::vector<ValueRef> values) {
    return target_tools().and_then(
        [&](TargetTools tools) { return tools.remove_values(target, std::move(values)); });
}

ProjectTools::Done ProjectTools::change_value(std::string_view target, SettingCategory category, std::size_t index,
                                              std::string value) {
    return target_tools().and_then([&](TargetTools tools) {
        return tools.change_value(target, category, index, std::move(value));
    });
}

ProjectTools::Done ProjectTools::change_visibility(std::string_view target, SettingCategory category,
                                                   std::size_t index, Visibility visibility) {
    return target_tools().and_then([&](TargetTools tools) {
        return tools.change_visibility(target, category, index, visibility);
    });
}

ProjectTools::Done ProjectTools::add_source(std::string_view target, const std::string& path) {
    return target_tools().and_then([&](TargetTools tools) { return tools.add_source(target, path); });
}

ProjectTools::Done ProjectTools::link_package(std::string_view target, const LinkedPackage& package,
                                              Visibility visibility) {
    return target_tools().and_then([&](TargetTools tools) { return tools.link_package(target, package, visibility); });
}

ProjectTools::Done ProjectTools::set_condition(std::string_view target, SettingCategory category, std::size_t index,
                                               const ConditionRequest& request) {
    return target_tools().and_then(
        [&](TargetTools tools) { return tools.set_condition(target, category, index, request); });
}

ProjectTools::Done ProjectTools::set_directory_condition(std::string_view source_path,
                                                         const std::optional<cmake::BlockCondition>& condition) {
    return target_tools().and_then(
        [&](TargetTools tools) { return tools.set_directory_condition(source_path, condition); });
}

ProjectTools::Done ProjectTools::create_option(const cmake::OptionCall& option) {
    return option_tools().and_then([&](OptionTools tools) { return tools.create_option(option); });
}

ProjectTools::Done ProjectTools::edit_option(std::string_view name, const cmake::OptionCall& option) {
    return option_tools().and_then([&](OptionTools tools) { return tools.edit_option(name, option); });
}

ProjectTools::Done ProjectTools::delete_option(std::string_view name) {
    return option_tools().and_then([&](OptionTools tools) { return tools.delete_option(name); });
}

ProjectTools::Done ProjectTools::add_namespace(std::string_view ns) {
    return target_tools().and_then([&](TargetTools tools) { return tools.add_namespace(ns); });
}

ProjectTools::Done ProjectTools::link_qt_modules(std::string_view target, const std::vector<std::string>& modules,
                                                 Visibility visibility, bool add_to_vcpkg) {
    return target_tools().and_then([&](TargetTools tools) {
        return tools.link_qt_modules(target, modules, visibility, add_to_vcpkg);
    });
}

ProjectTools::Done ProjectTools::set_target_auto(std::string_view target, model::QtAuto which, bool on) {
    return target_tools().and_then([&](TargetTools tools) { return tools.set_target_auto(target, which, on); });
}

ProjectTools::Done ProjectTools::set_project_auto(model::QtAuto which, bool on) {
    return target_tools().and_then([&](TargetTools tools) { return tools.set_project_auto(which, on); });
}

ProjectTools::Done ProjectTools::set_precompile_reuse(std::string_view target, std::string_view other) {
    return target_tools().and_then([&](TargetTools tools) { return tools.set_precompile_reuse(target, other); });
}

ProjectTools::Done ProjectTools::remove_precompile_reuse(std::string_view target) {
    return target_tools().and_then([&](TargetTools tools) { return tools.remove_precompile_reuse(target); });
}

ProjectTools::Done ProjectTools::move_target(std::string_view target, std::string_view folder) {
    return target_tools().and_then(
        [&](TargetTools tools) { return tools.move_target(target, folder, folders_(*source_folder_)); });
}

ProjectTools::Done ProjectTools::move_folder(std::string_view folder, std::string_view new_parent) {
    return target_tools().and_then(
        [&](TargetTools tools) { return tools.move_folder(folder, new_parent, folders_(*source_folder_)); });
}

ProjectTools::Done ProjectTools::add_preset(presets::PresetKind kind, std::string_view name) {
    return preset_tools().and_then([&](PresetTools* tools) { return tools->add_preset(kind, name); });
}

ProjectTools::Done ProjectTools::rename_preset(presets::PresetKind kind, std::string_view old_name,
                                               std::string_view new_name) {
    return preset_tools().and_then([&](PresetTools* tools) { return tools->rename_preset(kind, old_name, new_name); });
}

ProjectTools::Done ProjectTools::remove_preset(presets::PresetKind kind, std::string_view name) {
    return preset_tools().and_then([&](PresetTools* tools) { return tools->remove_preset(kind, name); });
}

ProjectTools::Done ProjectTools::set_preset_field(const presets::FieldChange& change) {
    return preset_tools().and_then([&](PresetTools* tools) { return tools->set_preset_field(change); });
}

ProjectTools::Done ProjectTools::set_preset_cache_variable(const presets::CacheVariableChange& change) {
    return preset_tools().and_then([&](PresetTools* tools) { return tools->set_preset_cache_variable(change); });
}

ProjectTools::Done ProjectTools::remove_preset_cache_variable(std::string_view preset, std::string_view name) {
    return preset_tools().and_then(
        [&](PresetTools* tools) { return tools->remove_preset_cache_variable(preset, name); });
}

}  // namespace agentic_cmake::tool
