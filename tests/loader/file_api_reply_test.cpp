#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "temp_folder.h"
#include "model/project.h"
#include "loader/file_api_reply.h"

using namespace agentic_cmake;
using model::TargetType;

namespace {

const std::filesystem::path FixtureBuild = std::filesystem::path{AGENTIC_CMAKE_TESTS_DIR} / "loader/data/file_api_reply";

model::Project read_fixture() {
    auto project = loader::read_file_api_reply(FixtureBuild);
    EXPECT_TRUE(project.has_value()) << project.error();
    return project.value_or(model::Project{});
}

model::Target target(const model::Project& project, const std::string& name) {
    const auto found = project.find_target(name);
    EXPECT_TRUE(found.has_value()) << name;
    return found.value_or(model::Target{});
}

// A copy of the fixture in a fresh temporary folder, to add or break files.
std::filesystem::path copy_fixture(const std::string& name) {
    const auto build = agentic_cmake::tests::process_temp_folder() / "file_api_reply" / name;
    std::filesystem::remove_all(build);
    std::filesystem::create_directories(build.parent_path());
    std::filesystem::copy(FixtureBuild, build, std::filesystem::copy_options::recursive);
    return build;
}

void write_file(const std::filesystem::path& path, const std::string& content) {
    std::ofstream{path} << content;
}

// Composed part by part, so that the path has only native separators, on Windows too.
const std::filesystem::path ReplyDir = std::filesystem::path{".cmake"} / "api" / "v1" / "reply";
const std::filesystem::path CodemodelFile = ReplyDir / "codemodel-v2-5973d8b007a09a04480c.json";

// Replaces the first occurrence of `from` with `to` in a file.
void edit_file(const std::filesystem::path& file, const std::string& from, const std::string& to) {
    std::ifstream stream{file};
    std::string content{std::istreambuf_iterator<char>{stream}, {}};
    stream.close();
    const auto at = content.find(from);
    EXPECT_NE(at, std::string::npos);
    content.replace(at, from.size(), to);
    write_file(file, content);
}

// Copies a fixture and replaces the first occurrence of `from` with `to` in its codemodel; returns the build folder.
std::filesystem::path fixture_with_codemodel_edit(const std::string& fixture, const std::string& from,
                                                  const std::string& to) {
    const auto build = copy_fixture(fixture);
    edit_file(build / CodemodelFile, from, to);
    return build;
}

// Copies the fixture and replaces the reply file of one target with the given JSON; returns the build folder.
std::filesystem::path fixture_with_target(const std::string& fixture, const std::string& target_file,
                                          const std::string& json) {
    const auto build = copy_fixture(fixture);
    write_file(build / ReplyDir / target_file, json);
    return build;
}

const std::string AppTargetFile = "target-app-049abe190581c0662947.json";
const std::string CoreTargetFile = "target-core-034905a0cedc70639525.json";
const std::string DocsTargetFile = "target-docs-304837ef5c06e30e06bc.json";

model::Target read_target_of(const std::filesystem::path& build, const std::string& name) {
    const auto project = loader::read_file_api_reply(build);
    EXPECT_TRUE(project.has_value()) << project.error();
    return target(project.value_or(model::Project{}), name);
}

}  // namespace

TEST(FileApiReply, DirectoriesHaveSourceParentAndSubdirectoriesInOrder) {
    const auto project = read_fixture();
    const auto& dirs = project.directories();

    ASSERT_EQ(dirs.size(), 3U);
    EXPECT_EQ(dirs[0].source_path, ".");
    EXPECT_EQ(dirs[0].parent, std::nullopt);
    EXPECT_EQ(dirs[0].subdirectories, (std::vector<std::size_t>{1, 2}));
    EXPECT_EQ(dirs[1].source_path, "lib");
    EXPECT_EQ(dirs[1].parent, std::optional<std::size_t>{0});
    EXPECT_EQ(dirs[2].source_path, "app");
    EXPECT_EQ(dirs[2].parent, std::optional<std::size_t>{0});
    EXPECT_EQ(dirs[1].targets, (std::vector<std::string>{"core", "headers"}));
}

TEST(FileApiReply, TargetsHaveNameTypeAndDirectory) {
    const auto project = read_fixture();
    const auto& dirs = project.directories();

    ASSERT_EQ(project.targets().size(), 4U);
    EXPECT_EQ(target(project, "app").type, TargetType::Executable);
    EXPECT_EQ(dirs.at(target(project, "app").directory).source_path, "app");
    EXPECT_EQ(target(project, "core").type, TargetType::StaticLibrary);
    EXPECT_EQ(dirs.at(target(project, "core").directory).source_path, "lib");
    EXPECT_EQ(target(project, "headers").type, TargetType::InterfaceLibrary);
    EXPECT_EQ(dirs.at(target(project, "headers").directory).source_path, "lib");
    EXPECT_EQ(target(project, "docs").type, TargetType::Utility);
    EXPECT_EQ(dirs.at(target(project, "docs").directory).source_path, ".");
}

TEST(FileApiReply, TargetsHaveTheirDependencies) {
    const auto project = read_fixture();

    EXPECT_EQ(target(project, "app").dependencies, std::vector<std::string>{"core"});
    EXPECT_EQ(target(project, "core").dependencies, std::vector<std::string>{"headers"});
}

TEST(FileApiReply, DefinitionIsTheAddCallOfTheTarget) {
    const auto project = read_fixture();

    EXPECT_EQ(target(project, "core").definition_file, "lib/CMakeLists.txt");
    EXPECT_EQ(target(project, "core").definition_line, 1);
    EXPECT_EQ(target(project, "headers").definition_line, 2);
    EXPECT_EQ(target(project, "app").definition_file, "app/CMakeLists.txt");
    EXPECT_EQ(target(project, "app").definition_line, 2);
    EXPECT_EQ(target(project, "docs").definition_file, "CMakeLists.txt");
    EXPECT_EQ(target(project, "docs").definition_line, 5);
}

TEST(FileApiReply, NewestIndexIsRead) {
    const auto build = copy_fixture("newest_index");
    write_file(build / ReplyDir / "index-2000-01-01T00-00-00-0000.json", "not json");

    const auto project = loader::read_file_api_reply(build);

    ASSERT_TRUE(project.has_value()) << project.error();
    EXPECT_EQ(project->targets().size(), 4U);
}

TEST(FileApiReply, MissingReplyNamesTheReplyFolder) {
    const auto build = agentic_cmake::tests::process_temp_folder() / "file_api_reply" / "no_reply";
    std::filesystem::remove_all(build);
    std::filesystem::create_directories(build);

    const auto project = loader::read_file_api_reply(build);

    ASSERT_FALSE(project.has_value());
    EXPECT_NE(project.error().find((build / ReplyDir).string()), std::string::npos) << project.error();
}

TEST(FileApiReply, MalformedTargetNamesTheFile) {
    const auto build = copy_fixture("malformed_target");
    const auto file = build / ReplyDir / "target-core-034905a0cedc70639525.json";
    write_file(file, "{ not json");

    const auto project = loader::read_file_api_reply(build);

    ASSERT_FALSE(project.has_value());
    EXPECT_NE(project.error().find(file.string()), std::string::npos) << project.error();
}

TEST(FileApiReply, TargetOfWrongShapeNamesTheFileWithoutRawException) {
    const auto build = copy_fixture("wrong_shape_target");
    const auto file = build / ReplyDir / "target-core-034905a0cedc70639525.json";
    write_file(file, R"({"x":1})");

    const auto project = loader::read_file_api_reply(build);

    ASSERT_FALSE(project.has_value());
    EXPECT_NE(project.error().find(file.string()), std::string::npos) << project.error();
    EXPECT_EQ(project.error().find("json.exception"), std::string::npos) << project.error();
}

TEST(FileApiReply, CodemodelOfWrongShapeNamesTheFileWithoutRawException) {
    const auto build = copy_fixture("wrong_shape_codemodel");
    const auto file = build / ReplyDir / "codemodel-v2-5973d8b007a09a04480c.json";
    write_file(file, R"({"x":1})");

    const auto project = loader::read_file_api_reply(build);

    ASSERT_FALSE(project.has_value());
    EXPECT_NE(project.error().find(file.string()), std::string::npos) << project.error();
    EXPECT_EQ(project.error().find("json.exception"), std::string::npos) << project.error();
}

TEST(FileApiReply, IndexOfWrongShapeNamesTheFileWithoutRawException) {
    const auto build = copy_fixture("wrong_shape_index");
    const auto file = build / ReplyDir / "index-2026-12-02T09-13-40-0946.json";
    write_file(file, R"({"objects":[{"kind":"codemodel"}]})");

    const auto project = loader::read_file_api_reply(build);

    ASSERT_FALSE(project.has_value());
    EXPECT_NE(project.error().find(file.string()), std::string::npos) << project.error();
    EXPECT_EQ(project.error().find("json.exception"), std::string::npos) << project.error();
}

TEST(FileApiReply, TargetWithDirectoryOutOfRangeNamesTheTargetFile) {
    const auto build = fixture_with_codemodel_edit("directory_out_of_range", R"("directoryIndex" : 2)",
                                                   R"("directoryIndex" : 99)");
    const auto reply = build / ReplyDir;

    const auto project = loader::read_file_api_reply(build);

    ASSERT_FALSE(project.has_value());
    const auto target_file = reply / "target-app-049abe190581c0662947.json";
    EXPECT_EQ(project.error(), "Malformed File API file " + target_file.string());
}

TEST(FileApiReply, DirectoryWithParentOutOfRangeNamesTheCodemodelFile) {
    const auto build = fixture_with_codemodel_edit("parent_out_of_range", R"("parentIndex" : 0)", R"("parentIndex" : 99)");

    const auto project = loader::read_file_api_reply(build);

    ASSERT_FALSE(project.has_value());
    EXPECT_EQ(project.error(), "Malformed File API file " + (build / CodemodelFile).string());
}

TEST(FileApiReply, DirectoryWithChildOutOfRangeNamesTheCodemodelFile) {
    const auto build = fixture_with_codemodel_edit("child_out_of_range", "\t\t\t\t\t\t2\n", "\t\t\t\t\t\t99\n");

    const auto project = loader::read_file_api_reply(build);

    ASSERT_FALSE(project.has_value());
    EXPECT_EQ(project.error(), "Malformed File API file " + (build / CodemodelFile).string());
}

// Visual Studio and Xcode add utility targets of their own, such as ZERO_CHECK, that are not the project's.
TEST(FileApiReply, GeneratorUtilityTargetsAreLeftOut) {
    const auto build = fixture_with_codemodel_edit("generator_targets", R"("name" : "docs")", R"("name" : "ZERO_CHECK")");
    edit_file(build / ReplyDir / "target-app-049abe190581c0662947.json", "\"dependencies\" : \n\t[",
              "\"dependencies\" : \n\t[\n\t\t{\n\t\t\t\"id\" : \"docs::@6890427a1f51a3e7e1df\"\n\t\t},");

    const auto project = loader::read_file_api_reply(build);

    ASSERT_TRUE(project.has_value()) << project.error();
    EXPECT_FALSE(project->find_target("ZERO_CHECK").has_value());
    EXPECT_EQ(project->targets().size(), 3U);
    EXPECT_EQ(target(*project, "app").dependencies, std::vector<std::string>{"core"});
    EXPECT_EQ(project->directories()[0].targets, std::vector<std::string>{});
}

// AUTOMOC / AUTOUIC / AUTORCC add <target>_autogen and <target>_autogen_timestamp_deps; CMake marks them
// isGeneratorProvided, and the targets of the project depend on them.
TEST(FileApiReply, QtAutogenTargetsAreLeftOut) {
    const auto build = fixture_with_codemodel_edit("autogen_targets", R"("name" : "docs")", R"("name" : "app_autogen")");
    edit_file(build / ReplyDir / DocsTargetFile, "\"name\" : \"docs\",",
              "\"isGeneratorProvided\" : true,\n\t\"name\" : \"app_autogen\",");
    edit_file(build / ReplyDir / AppTargetFile, "\"dependencies\" : \n\t[",
              "\"dependencies\" : \n\t[\n\t\t{\n\t\t\t\"id\" : \"docs::@6890427a1f51a3e7e1df\"\n\t\t},");

    const auto project = loader::read_file_api_reply(build);

    ASSERT_TRUE(project.has_value()) << project.error();
    EXPECT_FALSE(project->find_target("app_autogen").has_value());
    EXPECT_EQ(project->targets().size(), 3U);
    EXPECT_EQ(target(*project, "app").dependencies, std::vector<std::string>{"core"});
    EXPECT_EQ(project->directories()[0].targets, std::vector<std::string>{});
}

TEST(FileApiReply, DefinitionFollowsTheBacktraceToTheDirectoryCMakeLists) {
    const auto build = fixture_with_target("definition_through_helper", AppTargetFile, R"({
        "name": "app", "id": "app::@5f5a17c01335469806cb", "type": "EXECUTABLE", "backtrace": 2,
        "backtraceGraph": {
            "commands": ["add_executable", "app_helper"],
            "files": ["cmake/helpers.cmake", "app/CMakeLists.txt"],
            "nodes": [{"file": 1}, {"command": 1, "file": 1, "line": 1, "parent": 0},
                      {"command": 0, "file": 0, "line": 2, "parent": 1}]
        }
    })");

    const auto app = read_target_of(build, "app");

    EXPECT_EQ(app.definition_file, "app/CMakeLists.txt");
    EXPECT_EQ(app.definition_line, 1);
}

TEST(FileApiReply, DefinitionSkipsFramesOutsideTheSource) {
    const auto build = fixture_with_target("definition_outside_source", AppTargetFile, R"({
        "name": "app", "id": "app::@5f5a17c01335469806cb", "type": "EXECUTABLE", "backtrace": 3,
        "backtraceGraph": {
            "commands": ["add_executable", "_qt_internal_create_executable", "qt_add_executable"],
            "files": ["/opt/Qt/lib/cmake/Qt6Core/Qt6CoreMacros.cmake", "app/CMakeLists.txt"],
            "nodes": [{"file": 1}, {"command": 2, "file": 1, "line": 3, "parent": 0},
                      {"command": 1, "file": 0, "line": 640, "parent": 1},
                      {"command": 0, "file": 0, "line": 812, "parent": 2}]
        }
    })");

    const auto app = read_target_of(build, "app");

    EXPECT_EQ(app.definition_file, "app/CMakeLists.txt");
    EXPECT_EQ(app.definition_line, 3);
}

TEST(FileApiReply, DirectDefinitionIsKept) {
    const auto project = read_fixture();

    EXPECT_EQ(target(project, "app").definition_file, "app/CMakeLists.txt");
    EXPECT_EQ(target(project, "app").definition_line, 2);
    EXPECT_EQ(target(project, "docs").definition_file, "CMakeLists.txt");
    EXPECT_EQ(target(project, "docs").definition_line, 5);
}

TEST(FileApiReply, TargetWithoutBacktraceGetsItsDirectoryCMakeLists) {
    const auto build = fixture_with_target("definition_without_backtrace", AppTargetFile, R"({
        "name": "app", "id": "app::@5f5a17c01335469806cb", "type": "EXECUTABLE"
    })");

    const auto app = read_target_of(build, "app");

    EXPECT_EQ(app.definition_file, "app/CMakeLists.txt");
    EXPECT_EQ(app.definition_line, 0);
}

TEST(FileApiReply, BacktraceWithoutFrameInItsDirectoryHasNoLine) {
    const auto build = fixture_with_target("definition_from_other_directory", CoreTargetFile, R"({
        "name": "core", "id": "core::@306ed2d68c6501e8728f", "type": "STATIC_LIBRARY", "backtrace": 1,
        "backtraceGraph": {
            "commands": ["add_library"],
            "files": ["CMakeLists.txt"],
            "nodes": [{"file": 0}, {"command": 0, "file": 0, "line": 7, "parent": 0}]
        }
    })");

    const auto core = read_target_of(build, "core");

    EXPECT_EQ(core.definition_file, "lib/CMakeLists.txt");
    EXPECT_EQ(core.definition_line, 0);
}

TEST(FileApiReply, DeferredCallMarkerIsNotACall) {
    const auto build = fixture_with_target("definition_deferred_from_other_directory", DocsTargetFile, R"({
        "name": "docs", "id": "docs::@6890427a1f51a3e7e1df", "type": "UTILITY", "backtrace": 2,
        "backtraceGraph": {
            "commands": ["add_custom_target"],
            "files": ["lib/CMakeLists.txt", "CMakeLists.txt"],
            "nodes": [{"file": 1}, {"file": 1, "line": -1, "parent": 0},
                      {"command": 0, "file": 0, "line": 4, "parent": 1}]
        }
    })");

    const auto docs = read_target_of(build, "docs");

    EXPECT_EQ(docs.definition_file, "CMakeLists.txt");
    EXPECT_EQ(docs.definition_line, 0);
}

TEST(FileApiReply, TargetsHaveTheirEffectiveSettings) {
    const auto project = read_fixture();
    const auto app = target(project, "app");
    const auto headers = target(project, "headers");

    ASSERT_TRUE(app.effective.has_value());
    EXPECT_EQ(app.effective->compile_options, (std::vector<model::SettingValue>{{.value = "-arch arm64"}}));
    EXPECT_EQ(app.effective->sources, (std::vector<model::SettingValue>{{.value = "app/main.cpp"}}));
    EXPECT_EQ(app.effective->links, (std::vector<model::SettingValue>{{.value = "core"}}));
    ASSERT_TRUE(headers.effective.has_value());
    EXPECT_TRUE(headers.effective->compile_options.empty());
    EXPECT_TRUE(headers.effective->compile_features.empty());
}
