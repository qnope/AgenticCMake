// Real test of T10: reads a project with the static reader, applies edits, computes project_changes with a reader
// of the real files, prints the changes and writes them into a copy of the project.
#include <QCoreApplication>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

#include "loader/file_fetcher.h"
#include "loader/static_reader.h"
#include "model/project_edits.h"
#include "model/project_writer.h"
#include "model/target_structure_edits.h"

using namespace agentic_cmake;
using namespace agentic_cmake::model;
namespace fs = std::filesystem;

static std::optional<std::string> read_text(const fs::path& path) {
    std::ifstream in{path, std::ios::binary};
    if (!in) return std::nullopt;
    std::stringstream s;
    s << in.rdbuf();
    return s.str();
}

static PendingProject ok(const EditResult& r, const char* what) {
    if (!r) {
        std::cout << "EDIT REFUSED (" << what << "): " << r.error() << "\n";
        std::exit(3);
    }
    std::cout << "edit ok: " << what << "\n";
    return *r;
}

static std::size_t index_of(const PendingProject& p, std::string_view target, SettingCategory c, std::string_view v) {
    const auto t = *p.project.find_target(target);
    const auto& d = t.declared;
    const std::vector<SettingValue>* vs = c == SettingCategory::Links ? &d.links
                                        : c == SettingCategory::CompileFeatures ? &d.compile_features
                                        : c == SettingCategory::IncludeDirectories ? &d.include_directories
                                        : c == SettingCategory::Sources ? &d.sources
                                        : c == SettingCategory::CompileDefinitions ? &d.compile_definitions
                                                                                    : &d.compile_options;
    for (std::size_t i = 0; i < vs->size(); ++i)
        if ((*vs)[i].value == v) return i;
    std::cout << "value not found " << v << "\n";
    std::exit(4);
}

static std::size_t dir_index(const PendingProject& p, std::string_view path) {
    for (std::size_t i = 0; i < p.project.directories().size(); ++i)
        if (p.project.directories()[i].source_path == path) return i;
    std::cout << "directory not found '" << path << "'\n";
    std::exit(4);
}

static PendingProject scenario(const std::string& name, const PendingProject& p0) {
    const LinkedPackage fmt{.port = "fmt", .find_package_name = "fmt", .imported_target = "fmt::fmt"};
    if (name == "a1") {
        auto p = ok(link_package(p0, "app", fmt, Visibility::Private), "link fmt::fmt to app");
        p = ok(create_target(p, NewTarget{.name = "tool", .type = TargetType::Executable,
                                          .directory = dir_index(p, "."), .subdirectory = "tools"}),
               "create tool in tools");
        return ok(add_source(p, "tool", "tool.cpp"), "add source tool.cpp to tool");
    }
    if (name == "edits") {  // value edits, rename, remove the last Foo_Bar link
        auto p = ok(add_value(p0, "core", SettingCategory::CompileDefinitions, "CORE_FAST=1", Visibility::Public),
                    "add def CORE_FAST=1 PUBLIC to core");
        p = ok(change_value(p, "core", SettingCategory::IncludeDirectories,
                            index_of(p, "core", SettingCategory::IncludeDirectories, "include"), "include"),
               "change include dir (same)");
        p = ok(change_visibility(p, "core", SettingCategory::CompileFeatures,
                                 index_of(p, "core", SettingCategory::CompileFeatures, "cxx_std_20"),
                                 Visibility::Private),
               "cxx_std_20 -> PRIVATE");
        p = ok(remove_value(p, "core", SettingCategory::Links,
                            index_of(p, "core", SettingCategory::Links, "Foo_Bar::Foo_Bar")),
               "remove Foo_Bar::Foo_Bar link");
        return ok(rename_target(p, "core", "engine"), "rename core -> engine");
    }
    if (name == "delete_retype") {  // delete old, retype app? no: retype engine-less: core -> SHARED; drop spdlog
        auto p = ok(delete_target(p0, "old"), "delete old");
        p = ok(change_type(p, "core", TargetType::SharedLibrary), "core -> SHARED");
        return ok(remove_value(p, "core", SettingCategory::Links,
                               index_of(p, "core", SettingCategory::Links, "spdlog::spdlog")),
                  "remove spdlog::spdlog link");
    }
    if (name == "two_links") {  // fmt linked to two targets, new target in an existing directory
        auto p = ok(link_package(p0, "app", fmt, Visibility::Private), "link fmt to app");
        p = ok(link_package(p, "core", fmt, Visibility::Public), "link fmt to core");
        p = ok(create_target(p, NewTarget{.name = "helper", .type = TargetType::StaticLibrary,
                                          .directory = dir_index(p, "core")}),
               "create helper in core");
        p = ok(add_source(p, "helper", "helper.cpp"), "add helper.cpp");
        return ok(add_value(p, "helper", SettingCategory::Links, "core", Visibility::Public), "helper links core");
    }
    if (name == "link_unlink") {  // fmt linked then unlinked: nothing to write
        auto p = ok(link_package(p0, "app", fmt, Visibility::Private), "link fmt to app");
        return ok(remove_value(p, "app", SettingCategory::Links, index_of(p, "app", SettingCategory::Links, "fmt::fmt")),
                  "remove fmt::fmt from app");
    }
    if (name == "edits_rename_old") {  // same value edits, rename a target that has no locked call
        auto p = ok(add_value(p0, "core", SettingCategory::CompileDefinitions, "CORE_FAST=1", Visibility::Public),
                    "add def CORE_FAST=1 PUBLIC to core");
        p = ok(remove_value(p, "core", SettingCategory::Links,
                            index_of(p, "core", SettingCategory::Links, "Foo_Bar::Foo_Bar")),
               "remove Foo_Bar::Foo_Bar link");
        return ok(rename_target(p, "old", "legacy"), "rename old -> legacy");
    }
    if (name == "edits_norename") {  // the value edits of "edits" without the refused rename of core
        auto p = ok(add_value(p0, "core", SettingCategory::CompileDefinitions, "CORE_FAST=1", Visibility::Public),
                    "add def CORE_FAST=1 PUBLIC to core");
        p = ok(change_visibility(p, "core", SettingCategory::CompileFeatures,
                                 index_of(p, "core", SettingCategory::CompileFeatures, "cxx_std_20"),
                                 Visibility::Private),
               "cxx_std_20 -> PRIVATE");
        return ok(remove_value(p, "core", SettingCategory::Links,
                               index_of(p, "core", SettingCategory::Links, "Foo_Bar::Foo_Bar")),
                  "remove Foo_Bar::Foo_Bar link");
    }
    if (name == "delete_core") return ok(delete_target(p0, "core"), "delete core (has a locked value)");
    if (name == "delete_core_after_unlink") {  // remove old's and app's links, then delete core: still locked
        auto p = ok(delete_target(p0, "old"), "delete old");
        p = ok(remove_value(p, "app", SettingCategory::Links, index_of(p, "app", SettingCategory::Links, "core")),
               "remove core link of app");
        return ok(delete_target(p, "core"), "delete core");
    }
    if (name == "noedit") return p0;
    std::cout << "unknown scenario\n";
    std::exit(2);
}

int main(int argc, char** argv) {
    QCoreApplication app{argc, argv};
    const fs::path root = argv[1];
    const std::string name = argv[2];
    const fs::path out = argv[3];
    auto read = loader::read_project_statically(loader::local_file_reader(root));
    if (!read) {
        std::cout << "load error: " << read.error() << "\n";
        return 1;
    }
    const PendingProject p0{.source_folder = root, .project = read->project};
    const auto pending = scenario(name, p0);
    const auto changes =
        project_changes(read->project, pending, [&](const std::string& path) { return read_text(root / path); });
    if (!changes) {
        std::cout << "project_changes error: " << changes.error() << "\n";
        return 5;
    }
    std::cout << "number of changes: " << changes->size() << "\n";
    for (const auto& change : *changes) {
        const auto on_disk = read_text(root / change.path);
        std::cout << "===== " << change.path << "  old_text=" << (change.old_text ? "present" : "none (new file)")
                  << "  old_text matches disk=" << (change.old_text == on_disk ? "yes" : "NO") << "\n"
                  << change.new_text << "<<<END>>>\n";
        const auto target = out / change.path;
        fs::create_directories(target.parent_path());
        std::ofstream{target, std::ios::binary} << change.new_text;
    }
    return 0;
}
