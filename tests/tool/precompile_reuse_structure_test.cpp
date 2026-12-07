#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "tool/project_edits.h"
#include "tool/target_structure_edits.h"

using namespace agentic_cmake::model;
using namespace agentic_cmake::tool;

namespace {

constexpr auto Headers = SettingCategory::PrecompileHeaders;

SettingValue unlocked(std::string value, Visibility visibility = Visibility::None) {
    return {.value = std::move(value), .visibility = visibility, .call = {.file = "CMakeLists.txt", .line = 3}};
}

SettingValue locked(std::string value, Visibility visibility = Visibility::None) {
    return {.value = std::move(value),
            .visibility = visibility,
            .call = {.file = "CMakeLists.txt", .line = 5, .lock = CallLock::Written}};
}

// `core` is a static library with the given precompiled headers; `app` reuses them through an unlocked reuse;
// `tool`, when `locked_reuse` is set, reuses them through a locked reuse.
PendingProject sample_pending(std::vector<SettingValue> core_headers, bool locked_reuse = false) {
    Target core{.name = "core", .type = TargetType::StaticLibrary, .definition_file = "CMakeLists.txt", .editable = true};
    core.declared.precompile_headers = std::move(core_headers);
    Target app{.name = "app", .type = TargetType::Executable, .definition_file = "CMakeLists.txt", .editable = true};
    app.declared.precompile_reuse = {unlocked("core")};
    Directory directory{.source_path = ".", .targets = {"core", "app"}};
    std::vector<Target> targets{core, app};
    if (locked_reuse) {
        Target tool{.name = "tool", .type = TargetType::Executable, .definition_file = "CMakeLists.txt", .editable = true};
        tool.declared.precompile_reuse = {locked("core")};
        directory.targets.push_back("tool");
        targets.push_back(tool);
    }
    return PendingProject{.project = Project{{directory}, targets}};
}

PendingProject app_reusing_core(bool locked_reuse = false) {
    return sample_pending({unlocked("<vector>", Visibility::Public), unlocked("pch.h", Visibility::Private)},
                          locked_reuse);
}

const TargetSettings& declared(const PendingProject& pending, std::string_view name) {
    return std::ranges::find(pending.project.targets(), name, &Target::name)->declared;
}

std::vector<std::string> reuse_of(const PendingProject& pending, std::string_view name) {
    std::vector<std::string> names;
    for (const auto& reuse : declared(pending, name).precompile_reuse) {
        names.push_back(reuse.value);
    }
    return names;
}

std::vector<std::string> removed_warning(const std::string& target, const std::string& reused) {
    return {target + " reused the precompiled headers of " + reused + ": the reuse is removed"};
}

}  // namespace

TEST(PrecompileReuseStructureEdits, RenamingRenamesTheUnlockedReuseThatNamesTheTarget) {
    const auto result = rename_target(app_reusing_core(), "core", "base");

    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_EQ(reuse_of(*result, "app"), std::vector<std::string>{"base"});
    EXPECT_TRUE(result->changed_targets.contains("app"));
    EXPECT_TRUE(result->warnings.empty());
}

TEST(PrecompileReuseStructureEdits, RenamingIsRefusedWhenALockedReuseNamesTheTarget) {
    EXPECT_FALSE(rename_target(app_reusing_core(true), "core", "base").has_value());
}

TEST(PrecompileReuseStructureEdits, RenamingIsRefusedWhenAPrecompiledHeaderOfTheTargetIsLocked) {
    EXPECT_FALSE(rename_target(sample_pending({locked("<vector>", Visibility::Public)}), "core", "base").has_value());
}

TEST(PrecompileReuseStructureEdits, DeletingRemovesTheReuseThatNamesTheTargetWithAWarning) {
    const auto result = delete_target(app_reusing_core(), "core");

    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_TRUE(reuse_of(*result, "app").empty());
    EXPECT_TRUE(result->changed_targets.contains("app"));
    EXPECT_EQ(result->warnings, removed_warning("app", "core"));
}

TEST(PrecompileReuseStructureEdits, DeletingIsRefusedWhenALockedReuseNamesTheTarget) {
    EXPECT_FALSE(delete_target(app_reusing_core(true), "core").has_value());
}

TEST(PrecompileReuseStructureEdits, DeletingIsRefusedWhenTheReuseOfTheTargetIsLocked) {
    auto pending = app_reusing_core();
    auto targets = pending.project.targets();
    targets[1].declared.precompile_reuse = {locked("core")};
    pending.project = pending.project.with_targets(pending.project.directories(), std::move(targets));

    EXPECT_FALSE(delete_target(pending, "app").has_value());
}

TEST(PrecompileReuseStructureEdits, RemovingTheLastHeaderRemovesTheReuseWithAWarning) {
    const auto result = remove_value(sample_pending({unlocked("<vector>", Visibility::Public)}), "core", Headers, 0);

    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_TRUE(declared(*result, "core").precompile_headers.empty());
    EXPECT_TRUE(reuse_of(*result, "app").empty());
    EXPECT_TRUE(result->changed_targets.contains("app"));
    EXPECT_EQ(result->warnings, removed_warning("app", "core"));
}

TEST(PrecompileReuseStructureEdits, RemovingAHeaderThatIsNotTheLastKeepsTheReuse) {
    const auto result = remove_value(app_reusing_core(), "core", Headers, 0);

    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_EQ(reuse_of(*result, "app"), std::vector<std::string>{"core"});
    EXPECT_FALSE(result->changed_targets.contains("app"));
    EXPECT_TRUE(result->warnings.empty());
}

TEST(PrecompileReuseStructureEdits, RemovingTheLastHeaderKeepsALockedReuse) {
    const auto result =
        remove_value(sample_pending({unlocked("<vector>", Visibility::Public)}, true), "core", Headers, 0);

    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_EQ(reuse_of(*result, "tool"), std::vector<std::string>{"core"});
    EXPECT_EQ(result->warnings, removed_warning("app", "core"));
}

TEST(PrecompileReuseStructureEdits, RetypingToAnInterfaceLibraryRemovesTheReuseOfTheOthersWithAWarning) {
    const auto result = change_type(app_reusing_core(), "core", TargetType::InterfaceLibrary);

    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_TRUE(reuse_of(*result, "app").empty());
    EXPECT_TRUE(result->changed_targets.contains("app"));
    EXPECT_EQ(result->warnings, removed_warning("app", "core"));
}

TEST(PrecompileReuseStructureEdits, RetypingToAnotherTypeKeepsTheReuseOfTheOthers) {
    const auto result = change_type(app_reusing_core(), "core", TargetType::SharedLibrary);

    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_EQ(reuse_of(*result, "app"), std::vector<std::string>{"core"});
    EXPECT_TRUE(result->warnings.empty());
}

TEST(PrecompileReuseStructureEdits, RetypingToAnInterfaceLibraryMakesPublicHeadersInterfaceAndRemovesPrivateOnes) {
    const auto result = change_type(app_reusing_core(), "core", TargetType::InterfaceLibrary);

    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_EQ(declared(*result, "core").precompile_headers,
              std::vector<SettingValue>{unlocked("<vector>", Visibility::Interface)});
}

TEST(PrecompileReuseStructureEdits, RetypingToAnInterfaceLibraryRemovesTheReuseOfTheTarget) {
    const auto result = change_type(app_reusing_core(), "app", TargetType::InterfaceLibrary);

    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_TRUE(reuse_of(*result, "app").empty());
    EXPECT_TRUE(result->warnings.empty());
}

TEST(PrecompileReuseStructureEdits, RetypingToAnInterfaceLibraryIsRefusedForALockedHeader) {
    const auto pending = sample_pending({locked("pch.h", Visibility::Private)});

    EXPECT_FALSE(change_type(pending, "core", TargetType::InterfaceLibrary).has_value());
}

TEST(PrecompileReuseStructureEdits, RetypingToAnInterfaceLibraryIsRefusedForALockedReuse) {
    EXPECT_FALSE(change_type(app_reusing_core(true), "tool", TargetType::InterfaceLibrary).has_value());
}

TEST(PrecompileReuseStructureEdits, AcceptanceRenameThenDeleteTheReusedTarget) {
    const auto renamed = rename_target(app_reusing_core(), "core", "base");
    ASSERT_TRUE(renamed.has_value()) << renamed.error();
    EXPECT_EQ(reuse_of(*renamed, "app"), std::vector<std::string>{"base"});

    const auto deleted = delete_target(*renamed, "base");

    ASSERT_TRUE(deleted.has_value()) << deleted.error();
    EXPECT_TRUE(reuse_of(*deleted, "app").empty());
    EXPECT_EQ(deleted->warnings, removed_warning("app", "base"));
}

TEST(PrecompileReuseStructureEdits, AcceptanceRemoveTheLastHeaderOrRetypeTheReusedTarget) {
    const auto single = sample_pending({unlocked("<vector>", Visibility::Public)});

    for (const auto& result : {remove_value(single, "core", Headers, 0),
                               change_type(single, "core", TargetType::InterfaceLibrary)}) {
        ASSERT_TRUE(result.has_value()) << result.error();
        EXPECT_TRUE(reuse_of(*result, "app").empty());
        EXPECT_EQ(result->warnings, removed_warning("app", "core"));
    }
}
