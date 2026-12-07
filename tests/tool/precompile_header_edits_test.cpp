#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "tool/project_edits.h"

using namespace agentic_cmake::model;
using namespace agentic_cmake::tool;

namespace {

constexpr auto Headers = SettingCategory::PrecompileHeaders;

// `app` reuses nothing and has the locked header `<map>` when `locked_header` is set; `core` is a static
// library, `iface` an interface library, `zlib` an external target.
PendingProject sample_pending(bool locked_header = false) {
    Target app{.name = "app", .type = TargetType::Executable, .directory = 0, .editable = true};
    if (locked_header) {
        app.declared.precompile_headers = {
            {.value = "<map>",
             .visibility = Visibility::Private,
             .call = {.file = "CMakeLists.txt", .line = 5, .lock = CallLock::Written}}};
    }
    Target core{.name = "core", .type = TargetType::StaticLibrary, .directory = 0, .editable = true};
    Target iface{.name = "iface", .type = TargetType::InterfaceLibrary, .directory = 0, .editable = true};
    Target zlib{.name = "zlib", .type = TargetType::StaticLibrary, .external = true};
    return PendingProject{
        .project = Project{{Directory{.source_path = ".", .targets = {"app", "core", "iface"}}},
                           {app, core, iface, zlib}},
    };
}

// The sample project where `app` reuses the precompiled headers of `core`.
PendingProject app_reusing_core() {
    auto pending = sample_pending();
    auto targets = pending.project.targets();
    targets[0].declared.precompile_reuse = {{.value = "core", .call = {.file = "CMakeLists.txt", .line = 4}}};
    pending.project = pending.project.with_targets(pending.project.directories(), std::move(targets));
    return pending;
}

const std::vector<SettingValue>& headers_of(const PendingProject& pending, std::string_view name) {
    const auto& targets = pending.project.targets();
    return std::ranges::find(targets, name, &Target::name)->declared.precompile_headers;
}

std::vector<SettingValue> header(std::string value, Visibility visibility) {
    return {SettingValue{.value = std::move(value), .visibility = visibility}};
}

}  // namespace

TEST(PrecompileHeaderEdits, AddingAHeaderGivesItInThePendingTarget) {
    const auto result = add_value(sample_pending(), "app", Headers, "<vector>", Visibility::Private);

    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_EQ(headers_of(*result, "app"), header("<vector>", Visibility::Private));
    EXPECT_TRUE(result->changed_targets.contains("app"));
    EXPECT_TRUE(result->project.find_target("app")->declared.compile_options.empty());
}

TEST(PrecompileHeaderEdits, AddingTheSameHeaderTwiceChangesNothing) {
    const auto once = *add_value(sample_pending(), "app", Headers, "<vector>", Visibility::Private);

    const auto twice = add_value(once, "app", Headers, "<vector>", Visibility::Private);

    ASSERT_TRUE(twice.has_value()) << twice.error();
    EXPECT_EQ(*twice, once);
}

TEST(PrecompileHeaderEdits, ChangingTheValueAndTheVisibilityGivesTheNewOnes) {
    const auto added = *add_value(sample_pending(), "app", Headers, "<vector>", Visibility::Private);

    const auto renamed = change_value(added, "app", Headers, 0, "<map>");
    ASSERT_TRUE(renamed.has_value()) << renamed.error();
    const auto moved = change_visibility(*renamed, "app", Headers, 0, Visibility::Public);

    ASSERT_TRUE(moved.has_value()) << moved.error();
    EXPECT_EQ(headers_of(*moved, "app"), header("<map>", Visibility::Public));
}

TEST(PrecompileHeaderEdits, RemovingAHeaderRemovesIt) {
    const auto added = *add_value(sample_pending(), "app", Headers, "<vector>", Visibility::Private);

    const auto result = remove_value(added, "app", Headers, 0);

    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_TRUE(headers_of(*result, "app").empty());
}

TEST(PrecompileHeaderEdits, TheEditOfALockedHeaderIsRefusedWithTheMessageOfTheLockedValues) {
    const auto pending = sample_pending(true);
    const auto removed = remove_value(pending, "app", Headers, 0);
    const auto changed = change_value(pending, "app", Headers, 0, "<set>");
    const auto moved = change_visibility(pending, "app", Headers, 0, Visibility::Public);
    for (const auto& result : {removed, changed, moved}) {
        ASSERT_FALSE(result.has_value());
        EXPECT_EQ(result.error(), "The value <map> is locked: it is kept as written");
    }
}

TEST(PrecompileHeaderEdits, OnAnInterfaceLibraryOnlyAnInterfaceHeaderIsAccepted) {
    const auto refused = add_value(sample_pending(), "iface", Headers, "<vector>", Visibility::Private);
    const auto accepted = add_value(sample_pending(), "iface", Headers, "<vector>", Visibility::Interface);

    ASSERT_FALSE(refused.has_value());
    EXPECT_FALSE(refused.error().empty());
    ASSERT_TRUE(accepted.has_value()) << accepted.error();
    EXPECT_EQ(headers_of(*accepted, "iface"), header("<vector>", Visibility::Interface));
}

TEST(PrecompileHeaderEdits, AddingAHeaderToAnExternalTargetIsRefused) {
    const auto result = add_value(sample_pending(), "zlib", Headers, "<vector>", Visibility::Private);

    ASSERT_FALSE(result.has_value());
    EXPECT_FALSE(result.error().empty());
}

TEST(PrecompileHeaderEdits, AddingAHeaderToATargetWithAReuseIsRefused) {
    const auto result = add_value(app_reusing_core(), "app", Headers, "<vector>", Visibility::Private);

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error(), "app reuses the precompiled headers of core: remove the reuse first");
}

// A1: add `<vector>` PRIVATE, change it to `<map>` then to PUBLIC, then remove it.
TEST(PrecompileHeaderEdits, AcceptanceAddChangeAndRemoveAHeader) {
    const auto added = add_value(sample_pending(), "app", Headers, "<vector>", Visibility::Private);
    ASSERT_TRUE(added.has_value()) << added.error();
    EXPECT_EQ(headers_of(*added, "app"), header("<vector>", Visibility::Private));
    const auto renamed = change_value(*added, "app", Headers, 0, "<map>");
    ASSERT_TRUE(renamed.has_value()) << renamed.error();
    const auto moved = change_visibility(*renamed, "app", Headers, 0, Visibility::Public);
    ASSERT_TRUE(moved.has_value()) << moved.error();
    EXPECT_EQ(headers_of(*moved, "app"), header("<map>", Visibility::Public));
    const auto removed = remove_value(*moved, "app", Headers, 0);
    ASSERT_TRUE(removed.has_value()) << removed.error();
    EXPECT_TRUE(headers_of(*removed, "app").empty());
    EXPECT_TRUE(removed->changed_targets.contains("app"));
}
