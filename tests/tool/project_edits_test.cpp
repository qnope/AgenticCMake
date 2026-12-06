#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>

#include "tool/project_edits.h"

using namespace agentic_cmake::model;
using namespace agentic_cmake::tool;

namespace {

SettingValue unlocked(std::string value, Visibility visibility) {
    return {.value = std::move(value), .visibility = visibility, .call = {.file = "CMakeLists.txt", .line = 3}};
}

SettingValue locked(std::string value, Visibility visibility) {
    return {.value = std::move(value),
            .visibility = visibility,
            .call = {.file = "CMakeLists.txt", .line = 5, .lock = CallLock::Written}};
}

// `app` links `PRIVATE core` (unlocked) and has a locked definition; `iface` is an interface library; `zlib`
// is external.
PendingProject sample_pending(std::filesystem::path source_folder = {}) {
    Target app{.name = "app",
               .type = TargetType::Executable,
               .directory = 1,
               .dependencies = {"core"},
               .definition_file = "app/CMakeLists.txt",
               .editable = true};
    app.declared.links = {unlocked("core", Visibility::Private)};
    app.declared.compile_definitions = {locked("VERSION=${V}", Visibility::Private)};
    app.declared.sources = {unlocked("main.cpp", Visibility::Private)};
    Target core{.name = "core", .type = TargetType::StaticLibrary, .directory = 0, .editable = true};
    Target iface{.name = "iface", .type = TargetType::InterfaceLibrary, .directory = 0, .editable = true};
    Target zlib{.name = "zlib", .type = TargetType::StaticLibrary, .external = true};
    return PendingProject{
        .source_folder = std::move(source_folder),
        .project = Project{{Directory{.source_path = ".", .subdirectories = {1}, .targets = {"core", "iface"}},
                            Directory{.source_path = "app", .parent = 0, .targets = {"app"}}},
                           {app, core, iface, zlib}},
    };
}

const TargetSettings& declared(const PendingProject& pending, std::string_view name) {
    const auto& targets = pending.project.targets();
    return std::ranges::find(targets, name, &Target::name)->declared;
}

}  // namespace

TEST(ProjectEdits, AddingAValueAppendsItAndMarksTheTargetChanged) {
    const auto result = add_value(sample_pending(), "app", SettingCategory::CompileOptions, "-Wall", Visibility::Public);
    ASSERT_TRUE(result.has_value()) << result.error();
    const auto& options = declared(*result, "app").compile_options;
    ASSERT_EQ(options.size(), 1U);
    EXPECT_EQ(options[0].value, "-Wall");
    EXPECT_EQ(options[0].visibility, Visibility::Public);
    EXPECT_EQ(options[0].call.lock, CallLock::None);
    EXPECT_TRUE(result->changed_targets.contains("app"));
    EXPECT_FALSE(result->changed_targets.contains("core"));
}

TEST(ProjectEdits, EachCategoryReceivesItsOwnValue) {
    auto pending = sample_pending();
    for (const auto category : {SettingCategory::Sources, SettingCategory::IncludeDirectories,
                                SettingCategory::CompileDefinitions, SettingCategory::CompileFeatures}) {
        pending = *add_value(pending, "core", category, "x", Visibility::Public);
    }
    const auto& settings = declared(pending, "core");
    EXPECT_EQ(settings.sources, (std::vector{SettingValue{.value = "x", .visibility = Visibility::Public}}));
    EXPECT_EQ(settings.include_directories.size(), 1U);
    EXPECT_EQ(settings.compile_definitions.size(), 1U);
    EXPECT_EQ(settings.compile_features.size(), 1U);
    EXPECT_TRUE(settings.compile_options.empty());
    EXPECT_TRUE(settings.links.empty());
}

TEST(ProjectEdits, RemovingAValueRemovesIt) {
    const auto result = remove_value(sample_pending(), "app", SettingCategory::Links, 0);
    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_TRUE(declared(*result, "app").links.empty());
    EXPECT_TRUE(result->changed_targets.contains("app"));
}

TEST(ProjectEdits, ChangingAValueKeepsItsVisibilityAndCall) {
    const auto result = change_value(sample_pending(), "app", SettingCategory::Sources, 0, "app.cpp");
    ASSERT_TRUE(result.has_value()) << result.error();
    const auto& sources = declared(*result, "app").sources;
    ASSERT_EQ(sources.size(), 1U);
    EXPECT_EQ(sources[0].value, "app.cpp");
    EXPECT_EQ(sources[0].visibility, Visibility::Private);
    EXPECT_EQ(sources[0].call, (DeclaringCall{.file = "CMakeLists.txt", .line = 3}));
    EXPECT_TRUE(result->changed_targets.contains("app"));
}

TEST(ProjectEdits, ChangingAVisibilityKeepsTheValue) {
    const auto result = change_visibility(sample_pending(), "app", SettingCategory::Links, 0, Visibility::Public);
    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_EQ(declared(*result, "app").links,
              (std::vector{SettingValue{.value = "core", .visibility = Visibility::Public}}));
    EXPECT_TRUE(result->changed_targets.contains("app"));
}

TEST(ProjectEdits, EditsOfALockedValueAreRefusedWithAMessage) {
    const auto pending = sample_pending();
    const auto removed = remove_value(pending, "app", SettingCategory::CompileDefinitions, 0);
    const auto changed = change_value(pending, "app", SettingCategory::CompileDefinitions, 0, "V=1");
    const auto moved = change_visibility(pending, "app", SettingCategory::CompileDefinitions, 0, Visibility::Public);
    for (const auto& result : {removed, changed, moved}) {
        ASSERT_FALSE(result.has_value());
        EXPECT_FALSE(result.error().empty());
    }
}

TEST(ProjectEdits, EditsOfAnExternalTargetAreRefusedWithAMessage) {
    const auto pending = sample_pending();
    const auto result = add_value(pending, "zlib", SettingCategory::CompileOptions, "-O2", Visibility::Public);
    ASSERT_FALSE(result.has_value());
    EXPECT_FALSE(result.error().empty());
}

TEST(ProjectEdits, EditsOfAnUnknownTargetOrValueAreRefusedWithAMessage) {
    const auto pending = sample_pending();
    const auto unknown_target = add_value(pending, "nope", SettingCategory::Links, "core", Visibility::Public);
    const auto unknown_value = remove_value(pending, "app", SettingCategory::Links, 1);
    for (const auto& result : {unknown_target, unknown_value}) {
        ASSERT_FALSE(result.has_value());
        EXPECT_FALSE(result.error().empty());
    }
}

TEST(ProjectEdits, AVisibilityOtherThanInterfaceOnAnInterfaceLibraryIsRefused) {
    auto pending = *add_value(sample_pending(), "iface", SettingCategory::Links, "core", Visibility::Interface);
    EXPECT_EQ(declared(pending, "iface").links.size(), 1U);
    for (const auto visibility : {Visibility::None, Visibility::Public, Visibility::Private}) {
        const auto added = add_value(pending, "iface", SettingCategory::CompileOptions, "-O2", visibility);
        const auto changed = change_visibility(pending, "iface", SettingCategory::Links, 0, visibility);
        for (const auto& result : {added, changed}) {
            ASSERT_FALSE(result.has_value());
            EXPECT_FALSE(result.error().empty());
        }
    }
}

TEST(ProjectEdits, AddingAValueAlreadyThereWithTheSameVisibilityChangesNothing) {
    const auto result = add_value(sample_pending(), "app", SettingCategory::Links, "core", Visibility::Private);
    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_EQ(declared(*result, "app").links.size(), 1U);
    EXPECT_TRUE(result->changed_targets.empty());
}

TEST(ProjectEdits, AddingAValueAlreadyThereWithAnotherVisibilityAddsIt) {
    const auto result = add_value(sample_pending(), "app", SettingCategory::Links, "core", Visibility::Public);
    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_EQ(declared(*result, "app").links.size(), 2U);
}

TEST(ProjectEdits, LinkingAVcpkgPackageAddsTheLinkAndRecordsThePackage) {
    const LinkedPackage fmt{.port = "fmt", .find_package_name = "fmt", .imported_target = "fmt::fmt"};
    const auto result = link_package(sample_pending(), "app", fmt, Visibility::Public);
    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_EQ(declared(*result, "app").links,
              (std::vector{SettingValue{.value = "core", .visibility = Visibility::Private},
                           SettingValue{.value = "fmt::fmt", .visibility = Visibility::Public}}));
    EXPECT_EQ(result->packages, std::vector{fmt});
    EXPECT_TRUE(result->changed_targets.contains("app"));
}

TEST(ProjectEdits, LinkingAPackageTwiceToTwoTargetsRecordsItOnce) {
    const LinkedPackage fmt{.port = "fmt", .find_package_name = "fmt", .imported_target = "fmt::fmt"};
    const auto once = *link_package(sample_pending(), "app", fmt, Visibility::Public);
    const auto twice = link_package(once, "core", fmt, Visibility::Private);
    ASSERT_TRUE(twice.has_value()) << twice.error();
    EXPECT_EQ(twice->packages, std::vector{fmt});
    EXPECT_EQ(declared(*twice, "core").links.size(), 1U);
}

TEST(ProjectEdits, LinkingAPackageWithARefusedVisibilityIsRefused) {
    const LinkedPackage fmt{.port = "fmt", .find_package_name = "fmt", .imported_target = "fmt::fmt"};
    const auto result = link_package(sample_pending(), "iface", fmt, Visibility::Public);
    ASSERT_FALSE(result.has_value());
    EXPECT_FALSE(result.error().empty());
}

// A1: add the vcpkg package fmt, make `core` PUBLIC, then try to remove the locked definition.
TEST(ProjectEdits, AcceptanceLinkPackageChangeVisibilityAndRefuseLockedRemoval) {
    const LinkedPackage fmt{.port = "fmt", .find_package_name = "fmt", .imported_target = "fmt::fmt"};
    const auto linked = link_package(sample_pending(), "app", fmt, Visibility::Public);
    ASSERT_TRUE(linked.has_value()) << linked.error();
    const auto core_public = change_visibility(*linked, "app", SettingCategory::Links, 0, Visibility::Public);
    ASSERT_TRUE(core_public.has_value()) << core_public.error();
    EXPECT_EQ(declared(*core_public, "app").links,
              (std::vector{SettingValue{.value = "core", .visibility = Visibility::Public},
                           SettingValue{.value = "fmt::fmt", .visibility = Visibility::Public}}));
    EXPECT_EQ(core_public->packages, std::vector{fmt});
    EXPECT_EQ(core_public->changed_targets, (std::set<std::string, std::less<>>{"app"}));
    const auto refused = remove_value(*core_public, "app", SettingCategory::CompileDefinitions, 0);
    ASSERT_FALSE(refused.has_value());
    EXPECT_FALSE(refused.error().empty());
}

namespace {

// A source folder of its own for the running test, with `app/existing.cpp` on disk.
std::filesystem::path test_folder() {
    const auto* info = ::testing::UnitTest::GetInstance()->current_test_info();
    const auto folder = std::filesystem::temp_directory_path() / "agentic_cmake_project_edits_test" / info->name();
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder / "app");
    std::ofstream{folder / "app" / "existing.cpp"} << "int x;\n";
    return folder;
}

}  // namespace

TEST(ProjectEditsDisk, ASourceOnDiskIsAddedPrivateAndNotMarkedToCreate) {
    const auto result = add_source(sample_pending(test_folder()), "app", "existing.cpp");
    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_EQ(declared(*result, "app").sources.back(),
              (SettingValue{.value = "existing.cpp", .visibility = Visibility::Private}));
    EXPECT_TRUE(result->sources_to_create.empty());
    EXPECT_TRUE(result->changed_targets.contains("app"));
}

TEST(ProjectEditsDisk, AMissingSourceIsMarkedToCreateRelativeToTheSourceFolder) {
    const auto result = add_source(sample_pending(test_folder()), "app", "gen/missing.cpp");
    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_EQ(declared(*result, "app").sources.back(),
              (SettingValue{.value = "gen/missing.cpp", .visibility = Visibility::Private}));
    EXPECT_EQ(result->sources_to_create, std::vector<std::string>{"app/gen/missing.cpp"});
}

TEST(ProjectEditsDisk, ASourceOutsideTheSourceFolderIsRefusedWithAMessage) {
    const auto folder = test_folder();
    const auto outside_absolute = (folder.parent_path() / "outside.cpp").string();
    for (const std::string& path : {std::string{"../../outside.cpp"}, std::string{"../gen/../../outside.cpp"},
                                    outside_absolute}) {
        const auto result = add_source(sample_pending(folder), "app", path);

        ASSERT_FALSE(result.has_value()) << path;
        EXPECT_NE(result.error().find("outside"), std::string::npos) << result.error();
    }
}

TEST(ProjectEditsDisk, ASourceInAnotherFolderOfTheProjectIsKept) {
    const auto folder = test_folder();
    for (const std::string& path : {std::string{"../shared/common.cpp"}, (folder / "app/abs.cpp").string()}) {
        const auto result = add_source(sample_pending(folder), "app", path);

        ASSERT_TRUE(result.has_value()) << result.error();
        EXPECT_EQ(declared(*result, "app").sources.back().value, path);
    }
}

TEST(ProjectEdits, AnEditKeepsTheDeclaredOptions) {
    auto pending = sample_pending();
    const std::vector<DeclaredOption> options{{.name = "ENABLE_TESTS", .help = "Build the tests"}};
    pending.project = Project{pending.project.directories(), pending.project.targets(), {}, options};

    const auto result = add_value(pending, "app", SettingCategory::CompileOptions, "-Wall", Visibility::Public);

    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_EQ(result->project.options(), options);
}
