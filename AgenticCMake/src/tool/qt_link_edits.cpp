#include "tool/qt_link_edits.h"

#include <algorithm>
#include <set>
#include <utility>

#include "cmake/find_package_components.h"
#include "tool/project_edits.h"
#include "tool/project_workspace.h"
#include "vcpkg/manifest_features.h"
#include "vcpkg/qt_ports.h"
#include "vcpkg/vcpkg_manifest.h"

namespace agentic_cmake::tool {

namespace {

const std::string TopLevelFile = "CMakeLists.txt";
const std::string ManifestFile = "vcpkg.json";

std::string qt_link(std::string_view module) { return std::string{QtPackage} + "::" + std::string{module}; }

bool links(const PendingProject& pending, std::string_view target, std::string_view link) {
    const auto found = pending.project.find_target(target);
    return found && std::ranges::contains(found->declared.links, link, &SettingValue::value);
}

void record(PendingProject& pending, const std::string& module, bool add_to_vcpkg) {
    const auto found = std::ranges::find(pending.qt_modules, module, &model::LinkedQtModule::module);
    if (found == pending.qt_modules.end()) {
        pending.qt_modules.push_back({.module = module, .add_to_vcpkg = add_to_vcpkg});
    } else {
        found->add_to_vcpkg = found->add_to_vcpkg || add_to_vcpkg;
    }
}

// The modules `<module>` of the `Qt6::<module>` links of the targets of the project.
std::set<std::string, std::less<>> linked_modules(const Project& project) {
    const auto prefix = qt_link("");
    std::set<std::string, std::less<>> modules;
    for (const auto& target : project.targets()) {
        for (const auto& link : target.declared.links) {
            if (link.value.starts_with(prefix)) {
                modules.insert(link.value.substr(prefix.size()));
            }
        }
    }
    return modules;
}

std::vector<std::string> features_of(const vcpkg::QtPort& port) {
    return port.feature.empty() ? std::vector<std::string>{} : std::vector{port.feature};
}

std::expected<void, std::string> edit_manifest(WorkingFile& manifest, const vcpkg::ManifestResult& result) {
    return result.transform([&](const std::string& text) { manifest.set_text(text); });
}

// Removes the feature of `module` from the manifest, and its port when no module of `linked` has that port.
std::expected<void, std::string> remove_module_port(WorkingFile& manifest, std::string_view module,
                                                    const std::set<std::string, std::less<>>& linked) {
    const auto port = vcpkg::qt_port(module);
    if (!port) {
        return {};
    }
    if (auto removed = edit_manifest(manifest, vcpkg::remove_port_features(manifest.text(), port->port,
                                                                            features_of(*port)));
        !removed) {
        return removed;
    }
    const bool port_used = std::ranges::any_of(linked, [&](const std::string& other) {
        const auto other_port = vcpkg::qt_port(other);
        return other_port && other_port->port == port->port;
    });
    return port_used ? std::expected<void, std::string>{}
                     : edit_manifest(manifest, vcpkg::remove_port(manifest.text(), port->port));
}

std::expected<void, std::string> add_modules(const std::vector<model::LinkedQtModule>& modules,
                                             ProjectWorkspace& workspace) {
    std::vector<std::string> components;
    for (const auto& module : modules) {
        components.push_back(module.module);
    }
    auto& top = workspace.file(TopLevelFile);
    top.set_text(cmake::add_find_package_components(top.text(), QtPackage, components));
    for (const auto& module : modules) {
        const auto port = vcpkg::qt_port(module.module);
        if (!module.add_to_vcpkg || !port) {
            continue;
        }
        auto& manifest = workspace.file(ManifestFile);
        if (auto added = edit_manifest(manifest, vcpkg::add_port_features(manifest.text(), port->port,
                                                                          features_of(*port)));
            !added) {
            return added;
        }
    }
    return {};
}

std::expected<void, std::string> remove_modules(const std::vector<std::string>& modules,
                                                const std::set<std::string, std::less<>>& linked,
                                                ProjectWorkspace& workspace) {
    auto& top = workspace.file(TopLevelFile);
    top.set_text(cmake::remove_find_package_components(top.text(), QtPackage, modules));
    auto& manifest = workspace.file(ManifestFile);
    if (!manifest.old_text()) {
        return {};
    }
    for (const auto& module : modules) {
        if (auto removed = remove_module_port(manifest, module, linked); !removed) {
            return removed;
        }
    }
    return {};
}

}  // namespace

EditResult link_qt_modules(const PendingProject& pending, std::string_view target,
                           const std::vector<std::string>& modules, Visibility visibility, bool add_to_vcpkg) {
    EditResult result = pending;
    for (const auto& module : modules) {
        result = result.and_then([&](const PendingProject& edited) -> EditResult {
            if (links(edited, target, qt_link(module))) {
                return edited;
            }
            auto linked = add_value(edited, target, SettingCategory::Links, qt_link(module), visibility);
            if (linked) {
                record(*linked, module, add_to_vcpkg);
            }
            return linked;
        });
    }
    return result;
}

std::expected<void, std::string> write_qt_links(const Project& loaded, const PendingProject& pending,
                                                ProjectWorkspace& workspace) {
    const auto linked = linked_modules(pending.project);
    std::vector<model::LinkedQtModule> added;
    std::ranges::copy_if(pending.qt_modules, std::back_inserter(added),
                         [&](const model::LinkedQtModule& module) { return linked.contains(module.module); });
    std::vector<std::string> removed;
    std::ranges::set_difference(linked_modules(loaded), linked, std::back_inserter(removed));
    if (!added.empty()) {
        if (auto written = add_modules(added, workspace); !written) {
            return written;
        }
    }
    if (!removed.empty()) {
        return remove_modules(removed, linked, workspace);
    }
    return {};
}

}  // namespace agentic_cmake::tool
