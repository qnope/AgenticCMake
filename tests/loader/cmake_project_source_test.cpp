#include <algorithm>
#include <expected>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <ranges>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "temp_folder.h"
#include "cmake/cmake_cache.h"
#include "cmake/configure_command.h"
#include "cmake/configure_runner.h"
#include "loader/cmake_project_source.h"
#include "loader/project_loader.h"
#include "model/project.h"
#include "model/target_settings.h"

namespace {

namespace fs = std::filesystem;
using agentic_cmake::cmake::CacheEntry;
using agentic_cmake::cmake::ConfigureCommand;
using agentic_cmake::loader::CMakeProjectSource;

// A fresh copy of the fixture project in a temp folder of its own.
fs::path copy_fixture(const std::string& name) {
    const auto dir = agentic_cmake::tests::process_temp_folder() / "cmake_project_source_test" / name;
    fs::remove_all(dir);
    fs::create_directories(dir.parent_path());
    fs::copy(fs::path(AGENTIC_CMAKE_TESTS_DIR) / "loader/data/fixture_project", dir, fs::copy_options::recursive);
    return dir;
}

std::string file_text(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

std::vector<std::string> target_names(const agentic_cmake::model::Project& project) {
    return project.targets() | std::views::transform(&agentic_cmake::model::Target::name) |
           std::ranges::to<std::vector>();
}

std::vector<std::string> entry_names(const std::vector<CacheEntry>& entries) {
    return entries | std::views::transform(&CacheEntry::name) | std::ranges::to<std::vector>();
}

TEST(CMakeProjectSource, GivesTheProjectAndCacheOfLoadProjectWithItsBuildFolderAndTexts) {
    const auto source = copy_fixture("same");
    ASSERT_TRUE(agentic_cmake::loader::load_project(source, std::nullopt).has_value());
    const auto build = source / "build";
    const std::vector<CacheEntry> changes{{.name = "AGENTIC_TEST_FLAG", .type = "BOOL", .value = "ON"}};
    int runs = 0;
    const auto counting = [&](const ConfigureCommand& command) {
        ++runs;
        return agentic_cmake::cmake::run_configure(command);
    };
    const auto loaded = CMakeProjectSource{source, build, changes, counting}.load();
    ASSERT_TRUE(loaded.has_value()) << loaded.error();
    EXPECT_GE(runs, 1);
    const auto expected = agentic_cmake::loader::load_project(source, build, changes);
    ASSERT_TRUE(expected.has_value()) << expected.error();
    EXPECT_EQ(target_names(loaded->project), target_names(expected->project));
    EXPECT_EQ(loaded->project.find_target("app")->dependencies, std::vector<std::string>{"greet"});
    EXPECT_EQ(loaded->project.directories().size(), expected->project.directories().size());
    EXPECT_EQ(entry_names(loaded->variables), entry_names(expected->cache));
    EXPECT_EQ(loaded->build_folder, std::optional<fs::path>{build});
    EXPECT_FALSE(loaded->read_only);
    EXPECT_TRUE(loaded->missing_files.empty());
    ASSERT_TRUE(loaded->texts.contains("CMakeLists.txt"));
    EXPECT_EQ(loaded->texts.at("CMakeLists.txt"), file_text(source / "CMakeLists.txt"));
    ASSERT_TRUE(loaded->texts.contains("lib/CMakeLists.txt"));
    EXPECT_EQ(loaded->texts.at("lib/CMakeLists.txt"), file_text(source / "lib/CMakeLists.txt"));
}

TEST(CMakeProjectSource, FailedConfigureGivesItsError) {
    const auto source = copy_fixture("failed");
    const auto failing = [](const ConfigureCommand&) -> std::expected<std::string, std::string> {
        return std::unexpected("CMake Error: broken");
    };
    const auto loaded = CMakeProjectSource{source, std::nullopt, {}, failing}.load();
    ASSERT_FALSE(loaded.has_value());
    EXPECT_TRUE(loaded.error().contains("CMake Error: broken")) << loaded.error();
}


// A temporary C++ project, so that cmake gives compile groups: an executable with declared settings,
// linked through an alias to an interface library.
fs::path write_cxx_project(const std::string& name) {
    const auto dir = agentic_cmake::tests::process_temp_folder() / "cmake_project_source_test" / name;
    fs::remove_all(dir);
    fs::create_directories(dir);
    std::ofstream{dir / "main.cpp"} << "int main() { return 0; }\n";
    std::ofstream{dir / "CMakeLists.txt"} << "cmake_minimum_required(VERSION 3.20)\n"
                                             "project(demo LANGUAGES CXX)\n"
                                             "add_library(greet INTERFACE)\n"
                                             "add_library(demo::greet ALIAS greet)\n"
                                             "add_executable(app main.cpp)\n"
                                             "target_compile_definitions(app PRIVATE APP_FLAG=1)\n"
                                             "target_link_libraries(app PRIVATE demo::greet)\n";
    return dir;
}

TEST(CMakeProjectSource, ExecutableHasDeclaredAndEffectiveSettingsAndTheProjectItsAliases) {
    using agentic_cmake::model::SettingValue;
    using agentic_cmake::model::Visibility;
    const auto source = write_cxx_project("declared");

    const auto loaded = CMakeProjectSource{source, std::nullopt, {}}.load();

    ASSERT_TRUE(loaded.has_value()) << loaded.error();
    const auto app = loaded->project.find_target("app");
    ASSERT_TRUE(app.has_value());
    EXPECT_EQ(app->declared.compile_definitions,
              (std::vector<SettingValue>{{.value = "APP_FLAG=1", .visibility = Visibility::Private}}));
    EXPECT_EQ(app->declared.links,
              (std::vector<SettingValue>{{.value = "demo::greet", .visibility = Visibility::Private}}));
    EXPECT_EQ(app->declared.sources,
              (std::vector<SettingValue>{{.value = "main.cpp", .visibility = Visibility::Private}}));
    ASSERT_TRUE(app->effective.has_value());
    EXPECT_EQ(app->effective->compile_definitions, (std::vector<SettingValue>{{.value = "APP_FLAG=1"}}));
    EXPECT_EQ(loaded->project.aliases(),
              (agentic_cmake::model::Project::Aliases{{"demo::greet", "greet"}}));
}

// T7 A1: `tests` under `if(ENABLE_TESTS)`, the option OFF; the File API reply of the configure has no `tests`.
TEST(CMakeProjectSource, DirectoryUnderAFalseConditionKeepsItsEditableConditionAndItsFile) {
    using agentic_cmake::model::Directory;
    using agentic_cmake::model::Project;
    using agentic_cmake::model::Target;
    const auto dir = agentic_cmake::tests::process_temp_folder() / "cmake_project_source_test" / "false_condition";
    fs::remove_all(dir);
    fs::create_directories(dir / "tests");
    std::ofstream{dir / "CMakeLists.txt"} << "cmake_minimum_required(VERSION 3.28)\n"
                                             "project(t7 LANGUAGES CXX)\n"
                                             "option(ENABLE_TESTS \"Build the tests\" OFF)\n"
                                             "add_executable(app main.cpp)\n"
                                             "if(ENABLE_TESTS)\n"
                                             "    add_subdirectory(tests)\n"
                                             "endif()\n"
                                             "message(${ENABLE_TESTS})\n";
    std::ofstream{dir / "tests/CMakeLists.txt", std::ios::binary} << "add_executable(app_tests t.cpp)\n";
    const auto configured = [] {
        return agentic_cmake::loader::LoadedProject{
            .project = Project{{Directory{.source_path = ".", .targets = {"app"}}},
                               {Target{.name = "app", .definition_file = "CMakeLists.txt", .definition_line = 4}}},
            .cache = {},
            .build_folder = {}};
    };

    const auto loaded = CMakeProjectSource{dir, configured}.load();

    ASSERT_TRUE(loaded.has_value()) << loaded.error();
    const auto& directories = loaded->project.directories();
    const auto tests = std::ranges::find(directories, std::string{"tests"}, &Directory::source_path);
    ASSERT_NE(tests, directories.end());
    ASSERT_TRUE(tests->condition.has_value());
    EXPECT_EQ(tests->condition->option, (agentic_cmake::cmake::OptionTerm{.name = "ENABLE_TESTS"}));
    EXPECT_TRUE(tests->condition_editable);
    const auto app_tests = loaded->project.find_target("app_tests");
    ASSERT_TRUE(app_tests.has_value());
    EXPECT_TRUE(app_tests->conditional);
    ASSERT_TRUE(loaded->texts.contains("tests/CMakeLists.txt"));
    EXPECT_EQ(loaded->texts.at("tests/CMakeLists.txt"), "add_executable(app_tests t.cpp)\n");
}

// A temporary project without language, so that cmake needs no compiler nor Qt: it turns AUTOMOC ON for the
// project with set(), writes AUTOUIC OFF on its target and gives it a resource with qt_add_resources, which
// the project defines itself as a function that does nothing.
fs::path write_qt_project(const std::string& name) {
    const auto dir = agentic_cmake::tests::process_temp_folder() / "cmake_project_source_test" / name;
    fs::remove_all(dir);
    fs::create_directories(dir);
    std::ofstream{dir / "CMakeLists.txt"} << "cmake_minimum_required(VERSION 3.20)\n"
                                             "project(demo NONE)\n"
                                             "function(qt_add_resources)\n"
                                             "endfunction()\n"
                                             "set(CMAKE_AUTOMOC ON)\n"
                                             "add_library(core INTERFACE)\n"
                                             "set_target_properties(core PROPERTIES AUTOUIC OFF)\n"
                                             "qt_add_resources(core \"icons\" PREFIX \"/\" FILES a.png)\n";
    return dir;
}

TEST(CMakeProjectSource, QtProjectHasTheQtAutoStatesAndResourcesOfTheStaticReader) {
    using agentic_cmake::model::AutoOrigin;
    using agentic_cmake::model::ProjectAutoSource;
    using agentic_cmake::model::SettingValue;
    const auto source = write_qt_project("qt");

    const auto loaded = CMakeProjectSource{source, std::nullopt, {}}.load();

    ASSERT_TRUE(loaded.has_value()) << loaded.error();
    EXPECT_TRUE(loaded->project.qt_auto().moc.on);
    EXPECT_EQ(loaded->project.qt_auto().moc.source, ProjectAutoSource::Set);
    const auto core = loaded->project.find_target("core");
    ASSERT_TRUE(core.has_value());
    EXPECT_TRUE(core->qt_auto.moc.on);
    EXPECT_FALSE(core->qt_auto.uic.on);
    EXPECT_EQ(core->qt_auto.uic.origin, AutoOrigin::Written);
    EXPECT_EQ(core->declared.resources, (std::vector<SettingValue>{{.value = "a.png"}}));
}

}  // namespace
