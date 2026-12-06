#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "model/qt_auto.h"
#include "tool/command_stack.h"
#include "tool/edit_commands.h"
#include "tool/project_edits.h"
#include "tool/project_tools.h"
#include "tool/project_writer.h"
#include "tool/qt_auto_edits.h"
#include "tool/target_structure_edits.h"
#include "tool/target_tools.h"
#include "project_tools_test_helpers.h"

using namespace agentic_cmake::model;
using namespace agentic_cmake::tool;

namespace {

// A source folder that does not exist: no source of it exists on disk.
const std::filesystem::path NoFolder = "/nonexistent/agentic_cmake_qt_auto_edits_test";

using Files = std::map<std::string, std::string, std::less<>>;

const std::string TopLevelHeader = "cmake_minimum_required(VERSION 4.5)\n"
                                   "project(demo LANGUAGES CXX)\n";

// `app` in the top-level file, whose set_target_properties call holds OUTPUT_NAME only; `core` in `core/`, whose
// AUTOUIC is ON, written with set_property.
Files sample_files() {
    return {{"CMakeLists.txt", TopLevelHeader + "\n"
                                                "add_executable(app)\n"
                                                "target_sources(app PRIVATE main.cpp)\n"
                                                "set_target_properties(app PROPERTIES OUTPUT_NAME x)\n"
                                                "\n"
                                                "add_subdirectory(core)\n"},
            {"core/CMakeLists.txt", "add_library(core STATIC)\n"
                                    "target_sources(core PRIVATE core.cpp)\n"
                                    "set_property(TARGET core PROPERTY AUTOUIC ON)\n"}};
}

SettingValue source(std::string value, std::string file, int line) {
    return {.value = std::move(value),
            .visibility = Visibility::Private,
            .call = {.file = std::move(file), .line = line}};
}

TargetAutoSwitch written(bool on, std::string file, int line, CallLock lock = CallLock::None) {
    return {.on = on, .origin = AutoOrigin::Written, .call = {.file = std::move(file), .line = line, .lock = lock}};
}

// The project of sample_files().
Project sample_project() {
    Target app{.name = "app",
               .type = TargetType::Executable,
               .definition_file = "CMakeLists.txt",
               .definition_line = 4,
               .editable = true};
    app.declared.sources = {source("main.cpp", "CMakeLists.txt", 5)};
    Target core{.name = "core",
                .type = TargetType::StaticLibrary,
                .directory = 1,
                .definition_file = "core/CMakeLists.txt",
                .definition_line = 1,
                .editable = true};
    core.declared.sources = {source("core.cpp", "core/CMakeLists.txt", 2)};
    core.qt_auto.uic = written(true, "core/CMakeLists.txt", 3);
    return Project{{Directory{.source_path = ".", .subdirectories = {1}, .targets = {"app"}},
                    Directory{.source_path = "core", .parent = 0, .targets = {"core"}}},
                   {app, core}};
}

// `project` with the switch `which` of the target `name` replaced by `value`.
Project with_target_switch(const Project& project, std::string_view name, QtAuto which, TargetAutoSwitch value) {
    auto targets = project.targets();
    for (auto& target : targets) {
        if (target.name == name) {
            target.qt_auto.at(which) = std::move(value);
        }
    }
    return Project{project.directories(), std::move(targets), project.aliases(), project.name(), project.qt_auto()};
}

// `project` with the project switch `which` ON, from `source`, and every target inheriting it.
Project with_project_switch(const Project& project, QtAuto which, ProjectAutoSource source) {
    auto targets = project.targets();
    for (auto& target : targets) {
        target.qt_auto.at(which) = {.on = true};
    }
    auto qt_auto = project.qt_auto();
    qt_auto.at(which) = {.on = true, .source = source};
    return Project{project.directories(), std::move(targets), project.aliases(), project.name(), qt_auto};
}

PendingProject pending_of(Project project) { return {.source_folder = NoFolder, .project = std::move(project)}; }

PendingProject edited(const EditResult& result) {
    EXPECT_TRUE(result.has_value()) << result.error();
    return result.value_or(PendingProject{});
}

ReadFile reader(Files files) {
    return [files = std::move(files)](const std::string& path) -> std::optional<std::string> {
        const auto found = files.find(path);
        return found == files.end() ? std::nullopt : std::optional{found->second};
    };
}

// The new text of each file that the pending project changes, by path.
Files written_files(const Project& loaded, const PendingProject& pending, Files files = sample_files()) {
    const auto changes = project_changes(loaded, pending, reader(std::move(files)));
    EXPECT_TRUE(changes.has_value()) << changes.error();
    Files result;
    for (const auto& change : changes.value_or(std::vector<FileChange>{})) {
        result[change.path] = change.new_text;
    }
    return result;
}

TargetQtAuto switches_of(const PendingProject& pending, std::string_view name) {
    return pending.project.find_target(name).value_or(Target{}).qt_auto;
}

std::vector<std::string> sources_of(const PendingProject& pending, std::string_view name) {
    std::vector<std::string> values;
    for (const auto& value : pending.project.find_target(name).value_or(Target{}).declared.sources) {
        values.push_back(value.value);
    }
    return values;
}

// Pushes `edit` on the tools of a session of `loaded`: refused, nothing pushed and the pending project unchanged.
void expect_refused_and_unchanged(const Project& loaded,
                                  const std::function<TargetTools::Result(TargetTools&)>& edit) {
    CommandStack stack;
    EditSession session{stack, pending_of(loaded)};
    TargetTools tools{session};

    EXPECT_FALSE(edit(tools).has_value());

    EXPECT_FALSE(stack.can_undo());
    EXPECT_EQ(session.pending().project, loaded);
}

}  // namespace

TEST(QtAutoEdits, TargetOnAddsThePairToTheUnlockedPropertyCallOfTheTarget) {
    const auto pending = edited(set_target_auto(pending_of(sample_project()), "app", QtAuto::Moc, true));

    EXPECT_EQ(switches_of(pending, "app").moc, (TargetAutoSwitch{.on = true, .origin = AutoOrigin::Written}));
    EXPECT_TRUE(pending.changed_targets.contains("app"));
    EXPECT_EQ(written_files(sample_project(), pending),
              (Files{{"CMakeLists.txt", TopLevelHeader + "\n"
                                                         "add_executable(app)\n"
                                                         "target_sources(app PRIVATE main.cpp)\n"
                                                         "set_target_properties(app PROPERTIES OUTPUT_NAME x "
                                                         "AUTOMOC ON)\n"
                                                         "\n"
                                                         "add_subdirectory(core)\n"}}));
}

TEST(QtAutoEdits, TargetOnWithNoPropertyCallWritesACallOnItsOwnLineAfterTheAddCall) {
    const auto pending = edited(set_target_auto(pending_of(sample_project()), "core", QtAuto::Moc, true));

    EXPECT_EQ(written_files(sample_project(), pending),
              (Files{{"core/CMakeLists.txt", "add_library(core STATIC)\n"
                                             "target_sources(core PRIVATE core.cpp)\n"
                                             "set_target_properties(core PROPERTIES AUTOMOC ON)\n"
                                             "set_property(TARGET core PROPERTY AUTOUIC ON)\n"}}));
}

TEST(QtAutoEdits, TargetOffRemovesTheCallLeftWithNoProperty) {
    const auto pending = edited(set_target_auto(pending_of(sample_project()), "core", QtAuto::Uic, false));

    EXPECT_EQ(switches_of(pending, "core").uic, TargetAutoSwitch{});
    EXPECT_EQ(written_files(sample_project(), pending),
              (Files{{"core/CMakeLists.txt", "add_library(core STATIC)\n"
                                             "target_sources(core PRIVATE core.cpp)\n"}}));
}

TEST(QtAutoEdits, TargetOffRemovesThePairAndKeepsTheOtherProperties) {
    auto files = sample_files();
    files["CMakeLists.txt"] = TopLevelHeader + "\n"
                                               "add_executable(app)\n"
                                               "target_sources(app PRIVATE main.cpp)\n"
                                               "set_target_properties(app PROPERTIES OUTPUT_NAME x AUTOMOC ON)\n";
    const auto loaded = with_target_switch(sample_project(), "app", QtAuto::Moc, written(true, "CMakeLists.txt", 6));

    const auto pending = edited(set_target_auto(pending_of(loaded), "app", QtAuto::Moc, false));

    EXPECT_EQ(written_files(loaded, pending, files).at("CMakeLists.txt"),
              TopLevelHeader + "\n"
                               "add_executable(app)\n"
                               "target_sources(app PRIVATE main.cpp)\n"
                               "set_target_properties(app PROPERTIES OUTPUT_NAME x)\n");
}

TEST(QtAutoEdits, TargetSwitchIsRefusedWhenTheProjectSwitchIsOn) {
    const auto loaded = with_project_switch(sample_project(), QtAuto::Moc, ProjectAutoSource::Set);

    EXPECT_FALSE(set_target_auto(pending_of(loaded), "app", QtAuto::Moc, false).has_value());
    EXPECT_FALSE(set_target_auto(pending_of(loaded), "app", QtAuto::Moc, true).has_value());
}

TEST(QtAutoEdits, TargetSwitchIsRefusedWhenItsCallIsLocked) {
    const auto loaded = with_target_switch(sample_project(), "core", QtAuto::Uic,
                                           written(true, "core/CMakeLists.txt", 3, CallLock::Block));

    EXPECT_FALSE(set_target_auto(pending_of(loaded), "core", QtAuto::Uic, false).has_value());
}

TEST(QtAutoEdits, RefusedTargetSwitchPushesNothingAndKeepsThePendingProject) {
    expect_refused_and_unchanged(with_project_switch(sample_project(), QtAuto::Moc, ProjectAutoSource::Set),
                                 [](TargetTools& tools) { return tools.set_target_auto("app", QtAuto::Moc, false); });
}

TEST(QtAutoEdits, RefusedLockedTargetSwitchPushesNothingAndKeepsThePendingProject) {
    expect_refused_and_unchanged(with_target_switch(sample_project(), "core", QtAuto::Uic,
                                                    written(true, "core/CMakeLists.txt", 3, CallLock::Block)),
                                 [](TargetTools& tools) { return tools.set_target_auto("core", QtAuto::Uic, false); });
}

TEST(QtAutoEdits, ProjectOnWritesTheSetAfterProjectAndRemovesEveryPairOfTheTargets) {
    const auto pending = edited(set_project_auto(pending_of(sample_project()), QtAuto::Uic, true));

    EXPECT_EQ(pending.project.qt_auto().uic, (ProjectAutoSwitch{.on = true, .source = ProjectAutoSource::Set}));
    EXPECT_EQ(switches_of(pending, "core").uic, TargetAutoSwitch{.on = true});
    EXPECT_EQ(written_files(sample_project(), pending),
              (Files{{"CMakeLists.txt", TopLevelHeader + "set(CMAKE_AUTOUIC ON)\n"
                                                         "\n"
                                                         "add_executable(app)\n"
                                                         "target_sources(app PRIVATE main.cpp)\n"
                                                         "set_target_properties(app PROPERTIES OUTPUT_NAME x)\n"
                                                         "\n"
                                                         "add_subdirectory(core)\n"},
                     {"core/CMakeLists.txt", "add_library(core STATIC)\n"
                                             "target_sources(core PRIVATE core.cpp)\n"}}));
}

TEST(QtAutoEdits, ProjectOnIsOneEditWithOneUndo) {
    CommandStack stack;
    EditSession session{stack, pending_of(sample_project())};
    TargetTools tools{session};

    ASSERT_TRUE(tools.set_project_auto(QtAuto::Uic, true).has_value());
    EXPECT_EQ(session.pending().project.qt_auto().uic.on, true);

    stack.undo();
    EXPECT_FALSE(stack.can_undo());
    EXPECT_EQ(session.pending().project, sample_project());
}

TEST(QtAutoEdits, ProjectOnIsRefusedChangingNothingWhenATargetCallIsLocked) {
    expect_refused_and_unchanged(with_target_switch(sample_project(), "core", QtAuto::Uic,
                                                    written(true, "core/CMakeLists.txt", 3, CallLock::Written)),
                                 [](TargetTools& tools) { return tools.set_project_auto(QtAuto::Uic, true); });
}

TEST(QtAutoEdits, ProjectOffRemovesTheSetLine) {
    auto files = sample_files();
    files["CMakeLists.txt"] = TopLevelHeader + "set(CMAKE_AUTOUIC ON)\n"
                                               "\n"
                                               "add_executable(app)\n";
    auto loaded = with_project_switch(sample_project(), QtAuto::Uic, ProjectAutoSource::Set);

    const auto pending = edited(set_project_auto(pending_of(loaded), QtAuto::Uic, false));

    EXPECT_EQ(pending.project.qt_auto().uic, ProjectAutoSwitch{});
    EXPECT_EQ(switches_of(pending, "app").uic, TargetAutoSwitch{});
    EXPECT_EQ(written_files(loaded, pending, files),
              (Files{{"CMakeLists.txt", TopLevelHeader + "\n"
                                                         "add_executable(app)\n"}}));
}

TEST(QtAutoEdits, ProjectOffIsRefusedWhenItComesFromQtStandardProjectSetup) {
    const auto loaded = with_project_switch(sample_project(), QtAuto::Uic, ProjectAutoSource::StandardProjectSetup);

    const auto result = set_project_auto(pending_of(loaded), QtAuto::Uic, false);

    ASSERT_FALSE(result.has_value());
    EXPECT_NE(result.error().find("qt_standard_project_setup()"), std::string::npos) << result.error();
}

TEST(QtAutoEdits, OtherEditsKeepTheProjectSwitches) {
    const auto loaded = with_project_switch(sample_project(), QtAuto::Moc, ProjectAutoSource::Set);

    const auto valued =
        edited(add_value(pending_of(loaded), "app", SettingCategory::CompileDefinitions, "A", Visibility::Private));
    const auto created =
        edited(create_target(pending_of(loaded), {.name = "util", .type = TargetType::StaticLibrary}));

    EXPECT_EQ(valued.project.qt_auto(), loaded.qt_auto());
    EXPECT_EQ(created.project.qt_auto(), loaded.qt_auto());
}

TEST(QtAutoEdits, AddingAFormToATargetWhoseAutouicIsOffTurnsItOnWithAWarning) {
    const auto pending = edited(add_source(pending_of(sample_project()), "app", "form.ui"));

    EXPECT_EQ(sources_of(pending, "app"), (std::vector<std::string>{"main.cpp", "form.ui"}));
    EXPECT_EQ(switches_of(pending, "app").uic, (TargetAutoSwitch{.on = true, .origin = AutoOrigin::Written}));
    EXPECT_EQ(pending.warnings, std::vector<std::string>{"AUTOUIC was OFF on app: it is now ON"});
    const auto text = written_files(sample_project(), pending).at("CMakeLists.txt");
    EXPECT_EQ(text, TopLevelHeader + "\n"
                                     "add_executable(app)\n"
                                     "target_sources(app\n"
                                     "    PRIVATE\n"
                                     "        main.cpp\n"
                                     "        form.ui\n"
                                     ")\n"
                                     "set_target_properties(app PROPERTIES OUTPUT_NAME x AUTOUIC ON)\n"
                                     "\n"
                                     "add_subdirectory(core)\n");
    EXPECT_EQ(text.find("qt_wrap_ui"), std::string::npos);
}

TEST(QtAutoEdits, AddingAResourceToATargetWhoseAutorccIsOffTurnsItOnWithAWarning) {
    const auto pending = edited(add_source(pending_of(sample_project()), "core", "res.qrc"));

    EXPECT_EQ(sources_of(pending, "core"), (std::vector<std::string>{"core.cpp", "res.qrc"}));
    EXPECT_TRUE(switches_of(pending, "core").rcc.on);
    EXPECT_EQ(pending.warnings, std::vector<std::string>{"AUTORCC was OFF on core: it is now ON"});
    EXPECT_EQ(written_files(sample_project(), pending).at("core/CMakeLists.txt").find("qt_add_resources"),
              std::string::npos);
}

TEST(QtAutoEdits, AddingAFormToATargetWhoseAutouicIsOnChangesNoSwitch) {
    const auto pending = edited(add_source(pending_of(sample_project()), "core", "form.ui"));

    EXPECT_EQ(sources_of(pending, "core"), (std::vector<std::string>{"core.cpp", "form.ui"}));
    EXPECT_EQ(switches_of(pending, "core"), sample_project().find_target("core")->qt_auto);
    EXPECT_TRUE(pending.warnings.empty());
}

TEST(QtAutoEdits, AddingAFormOrAResourceWhenTheProjectSwitchIsOnChangesNoSwitch) {
    auto loaded = with_project_switch(sample_project(), QtAuto::Uic, ProjectAutoSource::StandardProjectSetup);
    loaded = with_project_switch(loaded, QtAuto::Rcc, ProjectAutoSource::Set);

    const auto pending = add_source(pending_of(loaded), "app", "form.ui")
                             .and_then([](const PendingProject& with_form) {
                                 return add_source(with_form, "app", "res.qrc");
                             });

    ASSERT_TRUE(pending.has_value()) << pending.error();
    EXPECT_EQ(sources_of(*pending, "app"), (std::vector<std::string>{"main.cpp", "form.ui", "res.qrc"}));
    EXPECT_EQ(switches_of(*pending, "app"), loaded.find_target("app")->qt_auto);
    EXPECT_TRUE(pending->warnings.empty());
}

TEST(QtAutoEdits, AddingAnOtherSourceGivesNoWarning) {
    const auto pending = edited(add_source(pending_of(sample_project()), "app", "a.cpp"));

    EXPECT_EQ(switches_of(pending, "app"), TargetQtAuto{});
    EXPECT_TRUE(pending.warnings.empty());
}

TEST(QtAutoEdits, UndoOfEachEditGivesBackTheFileText) {
    using Edit = std::function<TargetTools::Result(TargetTools&)>;
    struct Case {
        Project loaded;
        Files files;
        Edit edit;
    };
    auto files_with_set = sample_files();
    files_with_set["CMakeLists.txt"] = TopLevelHeader + "set(CMAKE_AUTORCC ON)\n";
    const std::vector<Case> cases{
        {sample_project(), sample_files(),
         [](TargetTools& tools) { return tools.set_target_auto("app", QtAuto::Moc, true); }},
        {sample_project(), sample_files(),
         [](TargetTools& tools) { return tools.set_target_auto("core", QtAuto::Uic, false); }},
        {sample_project(), sample_files(),
         [](TargetTools& tools) { return tools.set_project_auto(QtAuto::Uic, true); }},
        {with_project_switch(sample_project(), QtAuto::Rcc, ProjectAutoSource::Set), files_with_set,
         [](TargetTools& tools) { return tools.set_project_auto(QtAuto::Rcc, false); }},
        {sample_project(), sample_files(), [](TargetTools& tools) { return tools.add_source("app", "form.ui"); }},
        {sample_project(), sample_files(), [](TargetTools& tools) { return tools.add_source("core", "res.qrc"); }},
    };
    for (const auto& [loaded, files, edit] : cases) {
        CommandStack stack;
        EditSession session{stack, pending_of(loaded)};
        TargetTools tools{session};
        ASSERT_TRUE(edit(tools).has_value());
        ASSERT_FALSE(written_files(loaded, session.pending(), files).empty());

        stack.undo();

        EXPECT_TRUE(written_files(loaded, session.pending(), files).empty());
    }
}

namespace {

using agentic_cmake::tool::project_tools_test::Calls;
using agentic_cmake::tool::project_tools_test::MemoryPresets;
using agentic_cmake::tool::project_tools_test::SampleCMakeLists;

struct QtAutoProjectToolsTest : ::testing::Test {
    MemoryPresets presets;
    Calls calls;
    ProjectTools tools{calls.callbacks(), presets.factory()};

    void SetUp() override {
        tools.loaded({.project = project_tools_test::sample_project(), .source_folder = NoFolder});
    }

    std::string top_level_text() {
        return written_files(project_tools_test::sample_project(), tools.project().value(),
                             {{"CMakeLists.txt", SampleCMakeLists}})
            .at("CMakeLists.txt");
    }
};

}  // namespace

TEST_F(QtAutoProjectToolsTest, TargetThenProjectAutomocOn) {
    ASSERT_TRUE(tools.set_target_auto("app", QtAuto::Moc, true).has_value());
    EXPECT_EQ(top_level_text(), SampleCMakeLists + "set_target_properties(app PROPERTIES AUTOMOC ON)\n");

    ASSERT_TRUE(tools.set_project_auto(QtAuto::Moc, true).has_value());
    EXPECT_EQ(top_level_text(), "cmake_minimum_required(VERSION 4.5)\n"
                                "project(demo LANGUAGES CXX)\n"
                                "set(CMAKE_AUTOMOC ON)\n"
                                "\n"
                                "add_executable(app)\n"
                                "target_sources(app PRIVATE main.cpp)\n");
}

TEST_F(QtAutoProjectToolsTest, AddingAFormTurnsAutouicOnWithAWarning) {
    ASSERT_TRUE(tools.add_source("app", "form.ui").has_value());

    EXPECT_EQ(tools.project()->warnings, std::vector<std::string>{"AUTOUIC was OFF on app: it is now ON"});
    EXPECT_EQ(top_level_text(), "cmake_minimum_required(VERSION 4.5)\n"
                                "project(demo LANGUAGES CXX)\n"
                                "\n"
                                "add_executable(app)\n"
                                "target_sources(app\n"
                                "    PRIVATE\n"
                                "        main.cpp\n"
                                "        form.ui\n"
                                ")\n"
                                "set_target_properties(app PROPERTIES AUTOUIC ON)\n");
}

TEST_F(QtAutoProjectToolsTest, ReadOnlyProjectRefusesTheSwitches) {
    tools.loaded({.project = project_tools_test::sample_project(), .source_folder = NoFolder, .read_only = true});

    EXPECT_FALSE(tools.set_target_auto("app", QtAuto::Moc, true).has_value());
    EXPECT_FALSE(tools.set_project_auto(QtAuto::Moc, true).has_value());
}
