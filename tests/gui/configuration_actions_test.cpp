// What the window does with the panel "Configuration and output": Clean configuration, and the outcome of a load.
#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <QMessageBox>

#include "cmake/cmake_cache.h"
#include "cmake/cmake_messages.h"
#include "cmake/configure_command.h"
#include "gui/configuration_actions.h"
#include "gui/variables_panel.h"
#include "loader/project_source.h"
#include "model/project.h"
#include "tool/project_tools.h"

using namespace agentic_cmake;
using CleanResult = std::expected<void, std::string>;

namespace {

const std::string FailedOutput = "-- The CXX compiler identification is GNU 14.2.0\n"
                                 "CMake Error at CMakeLists.txt:3 (add_executable):\n"
                                 "  Cannot find source file:\n"
                                 "\n"
                                 "    main.cpp\n"
                                 "\n"
                                 "-- Configuring incomplete, errors occurred!\n";

const std::string WarningOutput = "-- Configuring done\n"
                                  "CMake Warning at libs/CMakeLists.txt:2 (message):\n"
                                  "  old option\n"
                                  "\n"
                                  "-- Generating done\n";

// The project `demo`, whose library `core` can be edited.
model::Project demo_project() {
    return model::Project{{model::Directory{.source_path = ".", .targets = {"core"}}},
                          {model::Target{.name = "core", .type = model::TargetType::StaticLibrary, .directory = 0,
                                         .definition_file = "CMakeLists.txt", .definition_line = 1,
                                         .editable = true}},
                          {},
                          "demo"};
}

// An Error message without location.
cmake::CMakeMessage error(std::string text) {
    return {.severity = cmake::CMakeSeverity::Error, .file = std::nullopt, .line = std::nullopt,
            .text = std::move(text)};
}

gui::LoadResult failed_configure() {
    return loader::SourcedProject{.project = demo_project(), .build_folder = "/dev/demo/build",
                                  .output = FailedOutput, .configure_failed = true};
}

}  // namespace

TEST(CleanConfirmation, NamesTheBuildFolderWithCancelAsDefaultButton) {
    const auto box = gui::clean_confirmation("/dev/demo/build");
    EXPECT_TRUE(box.text.contains(QString::fromStdString(std::filesystem::path{"/dev/demo/build"}.string())));
    EXPECT_TRUE(box.buttons.testFlag(QMessageBox::Yes));
    EXPECT_TRUE(box.buttons.testFlag(QMessageBox::Cancel));
    EXPECT_EQ(box.default_button, QMessageBox::Cancel);
}

TEST(CleanConfiguration, CleansTheBuildFolderOfTheSourceThenConfigures) {
    std::vector<std::filesystem::path> cleaned;
    int configured = 0;
    const auto problem = gui::clean_configuration(
        "/dev/demo/build", "/dev/demo",
        [&](const std::filesystem::path& build, const std::filesystem::path& source) {
            cleaned = {build, source};
            return CleanResult{};
        },
        [&] { ++configured; });
    EXPECT_FALSE(problem.has_value());
    EXPECT_EQ(cleaned, (std::vector<std::filesystem::path>{"/dev/demo/build", "/dev/demo"}));
    EXPECT_EQ(configured, 1);
}

TEST(CleanConfiguration, ARefusedCleanGivesAnErrorWithoutLocationAndNoConfigure) {
    int configured = 0;
    const auto problem = gui::clean_configuration(
        "/dev/demo", "/dev/demo",
        [](const std::filesystem::path&, const std::filesystem::path&) {
            return CleanResult{std::unexpected("Refusing to delete /dev/demo: it is the source folder")};
        },
        [&] { ++configured; });
    ASSERT_TRUE(problem.has_value());
    EXPECT_EQ(*problem, error("Refusing to delete /dev/demo: it is the source folder"));
    EXPECT_EQ(configured, 0);
}

TEST(LoadOutcome, AFailedConfigureShowsTheProjectAndRaisesItsProblemsWithoutBox) {
    const auto outcome = gui::load_outcome(failed_configure());
    EXPECT_TRUE(outcome.shows_project);
    ASSERT_EQ(outcome.problems.size(), 1u);
    EXPECT_EQ(outcome.problems, cmake::parse_cmake_messages(FailedOutput));
    EXPECT_TRUE(outcome.raise_problems);
    EXPECT_EQ(outcome.status, QString("Configuration failed"));
    EXPECT_FALSE(outcome.error_box);
}

TEST(LoadOutcome, ASuccessfulConfigureListsItsWarningsWithoutRaisingNorBox) {
    const gui::LoadResult loaded{loader::SourcedProject{.project = demo_project(), .output = WarningOutput}};
    const auto outcome = gui::load_outcome(loaded);
    EXPECT_TRUE(outcome.shows_project);
    ASSERT_EQ(outcome.problems.size(), 1u);
    EXPECT_EQ(outcome.problems[0].severity, cmake::CMakeSeverity::Warning);
    EXPECT_FALSE(outcome.raise_problems);
    EXPECT_TRUE(outcome.status.isEmpty());
    EXPECT_FALSE(outcome.error_box);
    EXPECT_TRUE(gui::load_outcome(gui::LoadResult{loader::SourcedProject{}}).problems.empty());
}

TEST(LoadOutcome, ALoadErrorAfterCMakeKeepsTheProjectAndRaisesTheStaticErrorThenTheMessages) {
    const gui::LoadResult failed{std::unexpected(loader::LoadError{.message = "No CMakeLists.txt in /dev/demo",
                                                                   .output = FailedOutput})};
    const auto outcome = gui::load_outcome(failed);
    EXPECT_FALSE(outcome.shows_project);
    ASSERT_EQ(outcome.problems.size(), 2u);
    EXPECT_EQ(outcome.problems[0], error("No CMakeLists.txt in /dev/demo"));
    EXPECT_EQ(outcome.problems[1], cmake::parse_cmake_messages(FailedOutput)[0]);
    EXPECT_TRUE(outcome.raise_problems);
    EXPECT_FALSE(outcome.error_box);
}

TEST(LoadOutcome, ALoadErrorWithoutCMakeOutputIsShownInABox) {
    const gui::LoadResult failed{std::unexpected(loader::LoadError{.message = "HTTP 404"})};
    const auto outcome = gui::load_outcome(failed);
    EXPECT_FALSE(outcome.shows_project);
    EXPECT_TRUE(outcome.error_box);
}

TEST(LoadOutcome, AFailedReconfigureKeepsThePendingVariableChanges) {
    tool::ProjectTools tools{{}};
    const std::vector<cmake::CacheEntry> cache{{.name = "WITH_MATH", .type = "BOOL", .value = "OFF"}};
    tools.loaded({.kind = tool::LoadKind::Open, .project = demo_project(), .source_folder = "/dev/demo",
                  .cache_entries = cache});
    ASSERT_TRUE(tools.set_variable("WITH_MATH", "ON").has_value());
    const auto failed = failed_configure();

    tools.loaded({.kind = tool::LoadKind::Reconfigure, .project = failed->project, .source_folder = "/dev/demo",
                  .cache_entries = gui::shown_entries(tool::LoadKind::Reconfigure, failed, cache)});

    EXPECT_TRUE(gui::keeps_pending_changes(failed));
    const auto pending = gui::pending_values(tools);
    ASSERT_EQ(pending.size(), 1u);
    EXPECT_EQ(pending[0].name, "WITH_MATH");
    EXPECT_EQ(pending[0].value, "ON");
}

TEST(LoadOutcome, AFailedConfigureListsTheMissingFilesAsWarningsWithoutBox) {
    auto failed = failed_configure();
    failed->missing_files = {{.path = "../outside/extra.cmake", .error = "is outside the project"}};
    const auto outcome = gui::load_outcome(failed);
    EXPECT_FALSE(outcome.missing_files_box);
    ASSERT_EQ(outcome.problems.size(), 2u);
    EXPECT_EQ(outcome.problems[0], cmake::parse_cmake_messages(FailedOutput)[0]);
    EXPECT_EQ(outcome.problems[1].severity, cmake::CMakeSeverity::Warning);
    EXPECT_FALSE(outcome.problems[1].line.has_value());
    EXPECT_TRUE(outcome.problems[1].text.contains("../outside/extra.cmake"));
    EXPECT_TRUE(outcome.problems[1].text.contains("is outside the project"));
}

TEST(LoadOutcome, ASuccessfulLoadShowsItsMissingFilesInABox) {
    const gui::LoadResult loaded{loader::SourcedProject{
        .project = demo_project(), .missing_files = {{.path = "extra.cmake", .error = "not found"}}}};
    const auto outcome = gui::load_outcome(loaded);
    EXPECT_TRUE(outcome.missing_files_box);
    EXPECT_TRUE(outcome.problems.empty());
    EXPECT_FALSE(gui::load_outcome(gui::LoadResult{loader::SourcedProject{}}).missing_files_box);
}

namespace {

const std::vector<cmake::CacheEntry> ReleaseCache{{.name = "CMAKE_BUILD_TYPE", .type = "STRING", .value = "Release"}};

// Tools on the project `demo` whose CMAKE_BUILD_TYPE Release was set to MinSizeRel, then configured.
void configure_min_size_rel(tool::ProjectTools& tools) {
    tools.loaded({.kind = tool::LoadKind::Open, .project = demo_project(), .source_folder = "/dev/demo",
                  .cache_entries = ReleaseCache});
    ASSERT_TRUE(tools.set_variable("CMAKE_BUILD_TYPE", "MinSizeRel").has_value());
    ASSERT_TRUE(tools.configure_variables().has_value());
}

void reload(tool::ProjectTools& tools, const gui::LoadResult& result) {
    tools.loaded({.kind = tool::LoadKind::Reconfigure, .project = demo_project(), .source_folder = "/dev/demo",
                  .cache_entries = gui::shown_entries(tool::LoadKind::Reconfigure, result, ReleaseCache),
                  .configure_failed = gui::keeps_pending_changes(result)});
}

void expect_min_size_rel_pending(const tool::ProjectTools& tools) {
    const auto pending = gui::pending_values(tools);
    ASSERT_EQ(pending.size(), 1u);
    EXPECT_EQ(pending[0].name, "CMAKE_BUILD_TYPE");
    EXPECT_EQ(pending[0].value, "MinSizeRel");
}

}  // namespace

TEST(LoadOutcome, AFailedReconfigureOfConfiguredVariablesKeepsThemPending) {
    tool::ProjectTools tools{{}};
    configure_min_size_rel(tools);
    reload(tools, failed_configure());
    expect_min_size_rel_pending(tools);
}

TEST(LoadOutcome, AReconfigureThatCannotLoadKeepsTheConfiguredVariablesPending) {
    tool::ProjectTools tools{{}};
    configure_min_size_rel(tools);
    tools.reconfigure_failed();
    expect_min_size_rel_pending(tools);
}

TEST(LoadOutcome, ASuccessfulReconfigureForgetsTheConfiguredVariables) {
    tool::ProjectTools tools{{}};
    configure_min_size_rel(tools);
    const std::vector<cmake::CacheEntry> configured{
        {.name = "CMAKE_BUILD_TYPE", .type = "STRING", .value = "MinSizeRel"}};
    reload(tools, gui::LoadResult{loader::SourcedProject{.project = demo_project(), .variables = configured}});
    EXPECT_TRUE(gui::pending_values(tools).empty());
    tools.reconfigure_failed();
    EXPECT_TRUE(gui::pending_values(tools).empty());
}

TEST(LoadOutcome, AnOpenOrASuccessShowsTheVariablesOfTheResult) {
    const std::vector<cmake::CacheEntry> previous{{.name = "OLD", .type = "BOOL", .value = "OFF"}};
    const std::vector<cmake::CacheEntry> read{{.name = "WITH_MATH", .type = "BOOL", .value = "ON"}};
    auto failed = failed_configure();
    failed->variables = read;
    EXPECT_EQ(gui::shown_entries(tool::LoadKind::Open, failed, previous).at(0).name, "WITH_MATH");
    const gui::LoadResult loaded{loader::SourcedProject{.variables = read}};
    EXPECT_EQ(gui::shown_entries(tool::LoadKind::Reconfigure, loaded, previous).at(0).name, "WITH_MATH");
}

TEST(LoggedConfigure, IsThePresetCommandOrTheBuildFolderWithTheChangesOrTheSource) {
    const auto preset = gui::logged_configure("/dev/demo", "/dev/demo/build", {}, "dev");
    EXPECT_EQ(preset.arguments, (std::vector<std::string>{"--preset", "dev"}));
    const auto build = gui::logged_configure("/dev/demo", "/dev/demo/build",
                                             {{.name = "A", .type = "BOOL", .value = "ON"}}, std::nullopt);
    EXPECT_EQ(build.arguments,
              (std::vector<std::string>{"-DA:BOOL=ON", std::filesystem::path{"/dev/demo/build"}.string()}));
    EXPECT_EQ(gui::logged_configure("/dev/demo", std::nullopt, {}, std::nullopt).arguments,
              cmake::configure_command_for_source("/dev/demo").arguments);
}
