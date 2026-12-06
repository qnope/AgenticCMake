#include <gtest/gtest.h>

#include <optional>
#include <string>

#include "model/project.h"
#include "tool/written_targets.h"

using namespace agentic_cmake::model;
using namespace agentic_cmake::tool;

namespace {

// `core` loaded from line 1, `ui` created and written at the end of the same file, as `project_changes` does.
const std::string WrittenText = "add_library(core STATIC)\n"
                                "target_sources(core PRIVATE core.cpp)\n"
                                "\n"
                                "add_library(ui SHARED)\n"
                                "target_sources(ui PRIVATE\n"
                                "    ui.cpp)\n"
                                "target_link_libraries(ui PUBLIC core)\n";

std::optional<std::string> read_written(const std::string& path) {
    return path == "CMakeLists.txt" ? std::optional{WrittenText} : std::nullopt;
}

SettingValue created_value(std::string value, Visibility visibility) {
    return {.value = std::move(value), .visibility = visibility};
}

Project created_ui_project() {
    Target core{.name = "core",
                .type = TargetType::StaticLibrary,
                .definition_file = "CMakeLists.txt",
                .definition_line = 1,
                .editable = true};
    core.declared.sources = {{.value = "core.cpp",
                              .visibility = Visibility::Private,
                              .call = {.file = "CMakeLists.txt", .line = 2}}};
    Target ui{.name = "ui", .type = TargetType::SharedLibrary, .definition_file = "CMakeLists.txt", .editable = true};
    ui.declared.sources = {created_value("ui.cpp", Visibility::Private)};
    ui.declared.links = {created_value("core", Visibility::Public)};
    return Project{{Directory{.source_path = ".", .targets = {"core", "ui"}}}, {core, ui}};
}

}  // namespace

TEST(WrittenTargets, CreatedTargetGetsTheLinesOfItsWrittenCalls) {
    const auto project = with_written_lines(created_ui_project(), read_written);

    const auto ui = project.find_target("ui");
    ASSERT_TRUE(ui.has_value());
    EXPECT_EQ(ui->definition_line, 4);
    EXPECT_EQ(ui->declared.sources[0].call, (DeclaringCall{.file = "CMakeLists.txt", .line = 5}));
    EXPECT_EQ(ui->declared.links[0].call, (DeclaringCall{.file = "CMakeLists.txt", .line = 7}));
}

TEST(WrittenTargets, LoadedTargetKeepsItsLines) {
    const auto project = with_written_lines(created_ui_project(), read_written);

    EXPECT_EQ(project.find_target("core")->definition_line, 1);
    EXPECT_EQ(project.find_target("core")->declared.sources[0].call.line, 2);
}

TEST(WrittenTargets, TargetNotWrittenInItsFileKeepsNoLine) {
    const auto project = with_written_lines(created_ui_project(), [](const std::string&) {
        return std::optional<std::string>{"add_library(other STATIC)\n"};
    });

    EXPECT_EQ(project.find_target("ui")->definition_line, 0);
    EXPECT_EQ(project.find_target("ui")->declared.sources[0].call.line, 0);
}
