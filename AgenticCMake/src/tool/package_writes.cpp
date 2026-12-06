#include "tool/package_writes.h"

#include <algorithm>
#include <cctype>
#include <iterator>
#include <set>
#include <string_view>

#include "cmake/find_package_edit.h"
#include "model/pending_project.h"
#include "model/project.h"
#include "tool/project_workspace.h"
#include "tool/qt_link_edits.h"
#include "vcpkg/vcpkg_manifest.h"

namespace agentic_cmake::tool {

namespace {

constexpr std::string_view TopLevelFile = "CMakeLists.txt";
constexpr std::string_view ManifestFile = "vcpkg.json";

// True when a target of the project links a value for which `links` is true.
template <class Predicate>
bool any_link(const Project& project, Predicate links) {
    return std::ranges::any_of(project.targets(), [&](const Target& target) {
        return std::ranges::any_of(target.declared.links,
                                   [&](const SettingValue& link) { return links(link.value); });
    });
}

std::expected<void, std::string> edit_manifest(WorkingFile& manifest, const vcpkg::ManifestResult& result) {
    if (!result) {
        return std::unexpected{result.error()};
    }
    manifest.set_text(*result);
    return {};
}

std::expected<void, std::string> add_packages(const PendingProject& pending, ProjectWorkspace& workspace) {
    for (const auto& package : pending.packages) {
        if (!any_link(pending.project, [&](std::string_view link) { return link == package.imported_target; })) {
            continue;
        }
        auto& top = workspace.file(std::string{TopLevelFile});
        top.set_text(cmake::add_find_package(top.text(), package.find_package_name));
        auto& manifest = workspace.file(std::string{ManifestFile});
        if (auto edited = edit_manifest(manifest, vcpkg::add_port(manifest.text(), package.port)); !edited) {
            return edited;
        }
    }
    return {};
}

// The package names (`<name>` of `<name>::...`) linked in the project, aliases of its targets and the Qt package
// (written by write_qt_links) left out.
std::set<std::string, std::less<>> linked_packages(const Project& project) {
    std::set<std::string, std::less<>> names;
    any_link(project, [&](std::string_view link) {
        const auto separator = link.find("::");
        if (separator != std::string_view::npos && !project.aliases().contains(link) &&
            link.substr(0, separator) != QtPackage) {
            names.insert(std::string{link.substr(0, separator)});
        }
        return false;
    });
    return names;
}

// The vcpkg port of a find_package name: in lower case, `_` replaced by `-`.
std::string port_of(std::string_view find_package_name) {
    std::string port;
    std::ranges::transform(find_package_name, std::back_inserter(port), [](char character) {
        return character == '_' ? '-' : static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
    });
    return port;
}

std::expected<void, std::string> remove_packages(const Project& loaded, const PendingProject& pending,
                                                 ProjectWorkspace& workspace) {
    const auto still_linked = linked_packages(pending.project);
    for (const auto& name : linked_packages(loaded)) {
        if (still_linked.contains(name)) {
            continue;
        }
        auto& top = workspace.file(std::string{TopLevelFile});
        top.set_text(cmake::remove_find_package(top.text(), name));
        auto& manifest = workspace.file(std::string{ManifestFile});
        if (!manifest.old_text()) {
            continue;
        }
        if (auto edited = edit_manifest(manifest, vcpkg::remove_port(manifest.text(), port_of(name))); !edited) {
            return edited;
        }
    }
    return {};
}

}  // namespace

std::expected<void, std::string> write_packages(const Project& loaded, const PendingProject& pending,
                                                ProjectWorkspace& workspace) {
    if (auto added = add_packages(pending, workspace); !added) {
        return added;
    }
    return remove_packages(loaded, pending, workspace);
}

}  // namespace agentic_cmake::tool
