#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "model/project.h"

using namespace agentic_cmake::model;

namespace {

Project make_project() {
    return Project{
        {
            Directory{.source_path = ".", .parent = std::nullopt, .subdirectories = {1}, .targets = {"app"}},
            Directory{.source_path = "lib", .parent = 0, .subdirectories = {}, .targets = {"core"}},
        },
        {
            Target{.name = "app", .type = TargetType::Executable, .directory = 0,
                   .dependencies = {"core"}, .definition_file = "CMakeLists.txt", .definition_line = 4},
            Target{.name = "core", .type = TargetType::StaticLibrary, .directory = 1,
                   .dependencies = {}, .definition_file = "lib/CMakeLists.txt", .definition_line = 1},
        }};
}

}  // namespace

TEST(ProjectModel, DirectoriesKnowTheirParentAndSubdirectories) {
    const auto project = make_project();
    const auto& root = project.directories().at(0);
    const auto& lib = project.directories().at(1);

    EXPECT_EQ(root.source_path, ".");
    EXPECT_EQ(root.parent, std::nullopt);
    EXPECT_EQ(root.subdirectories, std::vector<std::size_t>{1});
    EXPECT_EQ(root.targets, std::vector<std::string>{"app"});
    EXPECT_EQ(lib.source_path, "lib");
    EXPECT_EQ(lib.parent, std::optional<std::size_t>{0});
    EXPECT_TRUE(lib.subdirectories.empty());
    EXPECT_EQ(lib.targets, std::vector<std::string>{"core"});
}

TEST(ProjectModel, TargetFieldsAreReturnedAsGiven) {
    const auto project = make_project();
    const auto app = project.find_target("app");

    ASSERT_TRUE(app.has_value());
    EXPECT_EQ(app->name, "app");
    EXPECT_EQ(app->type, TargetType::Executable);
    EXPECT_EQ(project.directories().at(app->directory).source_path, ".");
    EXPECT_EQ(app->dependencies, std::vector<std::string>{"core"});
    EXPECT_EQ(app->definition_file, "CMakeLists.txt");
    EXPECT_EQ(app->definition_line, 4);
    EXPECT_EQ(project.targets().size(), 2U);
}

TEST(ProjectModel, FindTargetByName) {
    const auto project = make_project();

    const auto core = project.find_target("core");
    ASSERT_TRUE(core.has_value());
    EXPECT_EQ(core->type, TargetType::StaticLibrary);
    EXPECT_EQ(project.directories().at(core->directory).source_path, "lib");
    EXPECT_FALSE(project.find_target("unknown").has_value());
}

TEST(ProjectModel, TargetBuiltAsExternalIsExternal) {
    const Project project{{Directory{.source_path = "."}}, {Target{.name = "zlib", .external = true}}};

    const auto zlib = project.find_target("zlib");
    ASSERT_TRUE(zlib.has_value());
    EXPECT_TRUE(zlib->external);
    EXPECT_TRUE(project.targets().at(0).external);
}

TEST(ProjectModel, TargetBuiltWithoutExternalIsNotExternal) {
    const auto project = make_project();

    const auto app = project.find_target("app");
    ASSERT_TRUE(app.has_value());
    EXPECT_FALSE(app->external);
}

TEST(ProjectModel, DirectoryBuiltAsExternalIsExternal) {
    const Project project{
        {Directory{.source_path = "."}, Directory{.source_path = "build/_deps/googletest-src", .external = true}},
        {}};

    EXPECT_FALSE(project.directories().at(0).external);
    EXPECT_TRUE(project.directories().at(1).external);
}

TEST(ProjectModel, DefaultTargetIsNotConditional) {
    const Target target{};

    EXPECT_FALSE(target.conditional);
}

TEST(ProjectModel, TargetBuiltAsConditionalIsConditional) {
    const Project project{{Directory{.source_path = "."}},
                          {Target{.name = "gui", .conditional = true}, Target{.name = "core"}}};

    const auto gui = project.find_target("gui");
    ASSERT_TRUE(gui.has_value());
    EXPECT_TRUE(gui->conditional);
    EXPECT_TRUE(project.targets().at(0).conditional);
    EXPECT_FALSE(project.targets().at(1).conditional);
}

TEST(ProjectModel, DefaultTargetHasEmptyDeclaredAndNoEffectiveSettings) {
    const Target target{};

    EXPECT_EQ(target.declared, TargetSettings{});
    EXPECT_FALSE(target.effective.has_value());
}

TEST(ProjectModel, TargetSettingsAreReturnedAsGiven) {
    const TargetSettings declared{
        .links = {{.value = "core", .visibility = Visibility::Public}, {.value = "m"}},
        .compile_features = {{.value = "cxx_std_26", .visibility = Visibility::Public}},
        .compile_definitions = {{.value = "A=1", .visibility = Visibility::Private},
                                {.value = "B", .visibility = Visibility::Private}},
        .include_directories = {{.value = "inc", .visibility = Visibility::Interface}},
        .compile_options = {{.value = "-Wall", .visibility = Visibility::Private}},
        .sources = {{.value = "main.cpp", .visibility = Visibility::Private}},
    };
    const TargetSettings effective{
        .links = {{.value = "core"}},
        .compile_features = {{.value = "CXX 26"}},
        .compile_definitions = {{.value = "A=1"}, {.value = "B"}},
        .include_directories = {{.value = "/src/inc"}},
        .compile_options = {{.value = "-Wall"}, {.value = "-g"}},
        .sources = {{.value = "main.cpp"}},
    };
    const Project project{{Directory{.source_path = "."}},
                          {Target{.name = "app", .declared = declared, .effective = effective}, Target{.name = "core"}}};

    const auto app = project.find_target("app");
    ASSERT_TRUE(app.has_value());
    EXPECT_EQ(app->declared, declared);
    EXPECT_EQ(app->effective, std::optional<TargetSettings>{effective});
    EXPECT_EQ(app->declared.links.at(0).value, "core");
    EXPECT_EQ(app->declared.links.at(0).visibility, Visibility::Public);
    EXPECT_EQ(app->declared.links.at(1).visibility, Visibility::None);
    EXPECT_EQ(app->declared.include_directories.at(0).visibility, Visibility::Interface);
    EXPECT_EQ(app->effective->compile_options.at(1).value, "-g");
    EXPECT_EQ(project.targets().at(0).declared, declared);
    EXPECT_EQ(project.targets().at(0).effective, std::optional<TargetSettings>{effective});
    EXPECT_EQ(project.targets().at(1).declared, TargetSettings{});
    EXPECT_FALSE(project.targets().at(1).effective.has_value());
}

TEST(ProjectModel, ProjectBuiltWithoutAliasesHasNone) {
    const auto project = make_project();

    EXPECT_TRUE(project.aliases().empty());
}

TEST(ProjectModel, AliasesAreReturnedAsGiven) {
    const Project::Aliases aliases{{"demo::core", "core"}, {"demo::app", "app"}};
    const Project project{make_project().directories(), make_project().targets(), aliases};

    EXPECT_EQ(project.aliases(), aliases);
    EXPECT_EQ(project.aliases().at("demo::core"), "core");
    EXPECT_EQ(project.targets().size(), 2U);
}

TEST(ProjectModel, ProjectBuiltWithoutANameHasAnEmptyName) {
    EXPECT_EQ(make_project().name(), "");
}

TEST(ProjectModel, NameIsReturnedAsGiven) {
    const Project project{make_project().directories(), make_project().targets(), {}, "Demo"};

    EXPECT_EQ(project.name(), "Demo");
}
