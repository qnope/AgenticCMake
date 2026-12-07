#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "tool/precompile_reuse_edits.h"

using namespace agentic_cmake::model;
using namespace agentic_cmake::tool;

namespace {

SettingValue value(std::string text, CallLock lock = CallLock::None, Visibility visibility = Visibility::None) {
    return {.value = std::move(text),
            .visibility = visibility,
            .call = {.file = "CMakeLists.txt", .line = 2, .lock = lock}};
}

Target library(std::string name, TargetType type = TargetType::StaticLibrary) {
    return {.name = std::move(name), .type = type, .definition_file = "CMakeLists.txt", .editable = true};
}

Target with_header(Target target, Visibility visibility = Visibility::Private) {
    target.declared.precompile_headers = {value("<vector>", CallLock::None, visibility)};
    return target;
}

// The project `Demo`: `core` and `core2` with the header `<vector>`, `plain` without header, the interface
// libraries `iface` (with the header `<vector>` INTERFACE) and `headers`, the executable `app`, and the external
// `zlib`.
PendingProject pending_project() {
    auto app = library("app", TargetType::Executable);
    Target zlib{.name = "zlib", .type = TargetType::StaticLibrary, .external = true};
    zlib.declared.precompile_headers = {value("<zlib.h>")};
    auto iface = with_header(library("iface", TargetType::InterfaceLibrary), Visibility::Interface);
    std::vector<Target> targets{with_header(library("core")),  with_header(library("core2")), library("plain"),
                                iface, library("headers", TargetType::InterfaceLibrary), app, zlib};
    return PendingProject{
        .project = Project{{Directory{.source_path = ".",
                                      .targets = {"core", "core2", "plain", "iface", "headers", "app"}}},
                           std::move(targets),
                           {},
                           "Demo"},
    };
}

// The project where `app` reuses `core` with this lock.
PendingProject reusing_project(CallLock lock = CallLock::None) {
    auto pending = pending_project();
    auto targets = pending.project.targets();
    std::ranges::find(targets, std::string_view{"app"}, &Target::name)->declared.precompile_reuse = {value("core", lock)};
    pending.project = pending.project.with_targets(pending.project.directories(), std::move(targets));
    return pending;
}

const Target& target(const PendingProject& pending, std::string_view name) {
    return *std::ranges::find(pending.project.targets(), name, &Target::name);
}

std::vector<std::string> reuse_of(const PendingProject& pending, std::string_view name) {
    std::vector<std::string> names;
    std::ranges::transform(target(pending, name).declared.precompile_reuse, std::back_inserter(names),
                           &SettingValue::value);
    return names;
}

void expect_refused(const EditResult& result) {
    ASSERT_FALSE(result.has_value());
    EXPECT_FALSE(result.error().empty());
}

}  // namespace

TEST(PrecompileReuseEdits, SetsTheReuseToATargetWithHeaders) {
    const auto result = set_precompile_reuse(pending_project(), "app", "core");

    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_EQ(reuse_of(*result, "app"), std::vector<std::string>{"core"});
    EXPECT_EQ(target(*result, "app").declared.precompile_reuse.front().visibility, Visibility::None);
    EXPECT_TRUE(result->changed_targets.contains("app"));
}

TEST(PrecompileReuseEdits, SettingTheReuseAgainReplacesIt) {
    const auto result = set_precompile_reuse(reusing_project(), "app", "core2");

    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_EQ(reuse_of(*result, "app"), std::vector<std::string>{"core2"});
}

TEST(PrecompileReuseEdits, RemovesTheReuse) {
    const auto result = remove_precompile_reuse(reusing_project(), "app");

    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_TRUE(reuse_of(*result, "app").empty());
    EXPECT_TRUE(result->changed_targets.contains("app"));
}

TEST(PrecompileReuseEdits, RefusedWhenTheTargetHasAHeaderOfItsOwn) {
    expect_refused(set_precompile_reuse(pending_project(), "core2", "core"));
}

TEST(PrecompileReuseEdits, RefusedWhenTheOtherIsTheTargetItself) {
    auto pending = pending_project();
    expect_refused(set_precompile_reuse(pending, "app", "app"));
    expect_refused(set_precompile_reuse(pending, "core", "core"));
}

TEST(PrecompileReuseEdits, RefusedWhenTheOtherIsNotATargetOfTheProject) {
    const auto pending = pending_project();
    expect_refused(set_precompile_reuse(pending, "app", "unknown"));
    expect_refused(set_precompile_reuse(pending, "app", "zlib"));
    expect_refused(set_precompile_reuse(pending, "unknown", "core"));
    expect_refused(set_precompile_reuse(pending, "zlib", "core"));
}

TEST(PrecompileReuseEdits, RefusedWhenTheOtherHasNoHeaderOfItsOwn) {
    expect_refused(set_precompile_reuse(pending_project(), "app", "plain"));
}

TEST(PrecompileReuseEdits, RefusedWhenTheTargetOrTheOtherIsAnInterfaceLibrary) {
    const auto pending = pending_project();
    expect_refused(set_precompile_reuse(pending, "app", "iface"));
    expect_refused(set_precompile_reuse(pending, "headers", "core"));
}

TEST(PrecompileReuseEdits, RefusedWhenTheReuseIsLocked) {
    const auto pending = reusing_project(CallLock::Block);
    expect_refused(set_precompile_reuse(pending, "app", "core2"));
    expect_refused(remove_precompile_reuse(pending, "app"));
    EXPECT_EQ(reuse_of(pending, "app"), std::vector<std::string>{"core"});
}
