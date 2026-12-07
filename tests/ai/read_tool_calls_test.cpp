#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <expected>
#include <string>
#include <string_view>

#include "ai/condition_arguments.h"
#include "model/pending_project.h"
#include "model/target_settings.h"
#include "read_tool_calls_fixture.h"
#include "tool/project_tools.h"

using namespace agentic_cmake;
using namespace agentic_cmake::read_tools_fixture;

// The results are compared as text, keys sorted as nlohmann::json writes them: parsing them back costs more than
// the 1 ms of a test under the sanitizers.
namespace {

void expect_part(const std::string& text, std::string_view part) {
    EXPECT_TRUE(text.contains(part)) << part << "\nis not in\n" << text;
}

std::string with_condition(std::string_view before, const nlohmann::json& condition, std::string_view after) {
    return std::string{before} + condition.dump() + std::string{after};
}

}  // namespace

TEST_F(ReadToolCallsTest, ReadStateWithNoProjectGivesTheSevenFields) {
    EXPECT_EQ(text("read_state"),
              R"({"loaded":false,"read_only":false,"redo_text":"","source_folder":"",)"
              R"("target_edits_pending":false,"undo_text":"","variable_values_pending":false})");
}

TEST_F(ReadToolCallsTest, ReadStateOfALoadedProjectWithEditsGivesThePendingFlagsAndTheUndoText) {
    load();
    ASSERT_TRUE(tools.rename_target("app", "viewer").has_value());
    ASSERT_TRUE(tools.set_variable("OPT", "ON").has_value());
    const auto undo_text = tools.state().undo_text;
    ASSERT_FALSE(undo_text.empty());

    EXPECT_EQ(text("read_state"), R"({"loaded":true,"read_only":false,"redo_text":"","source_folder":"/demo",)"
                                  R"("target_edits_pending":true,"undo_text":)" +
                                      nlohmann::json(undo_text).dump() + R"(,"variable_values_pending":true})");
}

TEST_F(ReadToolCallsTest, ReadProjectGivesTheNameTheFolderTheDirectoriesTheTargetsAndTheOptions) {
    load();

    const auto project = text("read_project");

    expect_part(project, R"("name":"demo")");
    expect_part(project, R"("source_folder":"/demo")");
    expect_part(project, with_condition(R"("directories":[{"condition":null,"condition_editable":true,"path":"."},)"
                                        R"({"condition":null,"condition_editable":true,"path":"libs"},)"
                                        R"({"condition":null,"condition_editable":true,"path":"libs/core"},)"
                                        R"({"condition":)",
                                        ai::block_condition_json(UseApp),
                                        R"(,"condition_editable":false,"path":"app"}])"));
    expect_part(project, R"("targets":[{"directory":"libs/core","name":"core","type":"static_library"},)"
                         R"({"directory":"app","name":"app","type":"executable"}])");
    expect_part(project,
                R"("options":[{"default_on":true,"editable":true,"help":"Build the app","name":"USE_APP"}])");
}

TEST_F(ReadToolCallsTest, ReadProjectWithNoEditGivesNoPendingChange) {
    load();

    const auto project = text("read_project");

    for (const auto* field :
         {"changed_targets", "changed_directories", "sources_to_create", "disk_moves", "warnings"}) {
        expect_part(project, "\"" + std::string{field} + "\":[]");
    }
}

TEST_F(ReadToolCallsTest, ReadProjectGivesTheChangedTargetTheSourceToCreateAndTheWarningOfANewForm) {
    load();
    ASSERT_TRUE(tools.add_source("app", "form.ui").has_value());

    const auto project = text("read_project");

    expect_part(project, R"("changed_targets":["app"])");
    expect_part(project, R"("sources_to_create":["app/form.ui"])");
    expect_part(project, R"("warnings":["AUTOUIC was OFF on app: it is now ON"])");
}

TEST_F(ReadToolCallsTest, ReadProjectGivesTheChangedDirectory) {
    load();
    ASSERT_TRUE(tools.set_directory_condition("libs", UseApp).has_value());

    expect_part(text("read_project"), R"("changed_directories":["libs"])");
}

TEST_F(ReadToolCallsTest, ReadProjectGivesTheDiskMovesOfAMovedTarget) {
    load();
    ASSERT_TRUE(tools.move_target("core", "app").has_value());

    expect_part(text("read_project"),
                R"("disk_moves":[{"from":"libs/core/core.cpp","kind":"file","to":"app/core.cpp"}])");
}

TEST_F(ReadToolCallsTest, ReadProjectGivesTheDiskMoveOfAMovedFolder) {
    load();
    ASSERT_TRUE(tools.move_folder("libs/core", "app").has_value());

    expect_part(text("read_project"), R"("disk_moves":[{"from":"libs/core","kind":"folder","to":"app/core"}])");
}

TEST_F(ReadToolCallsTest, ReadTargetGivesTheNameTheTypeAndTheChains) {
    load();

    const auto core = text("read_target", R"({"name":"core"})");

    expect_part(core, with_condition(R"({"chains":[[)", ai::block_condition_json(OnWindows), R"(,null]],)"));
    expect_part(core, R"("name":"core")");
    expect_part(core, R"("type":"static_library")");
}

TEST_F(ReadToolCallsTest, ReadTargetGivesEachDeclaredValuePerCategory) {
    load();

    const auto core = text("read_target", R"({"name":"core"})");

    expect_part(core, with_condition(R"("compile_definitions":[)"
                                     R"({"branch":null,"configuration":null,"index":0,"value":"CORE",)"
                                     R"("visibility":"public"},)"
                                     R"({"branch":{"branch":0,"chain":0},"configuration":)",
                                     ai::configuration_term_json(InDebug),
                                     R"(,"index":1,"value":"WIN_ONLY","visibility":"private"}])"));
    expect_part(core, R"("sources":[{"branch":null,"configuration":null,"index":0,"value":"core.cpp",)"
                      R"("visibility":"private"}])");
    for (const auto* category : {"include_directories", "compile_options", "compile_features", "links", "aliases"}) {
        expect_part(core, "\"" + std::string{category} + "\":[]");
    }
}

// B12: the headers with their visibility, and the reuse (null when there is none).
TEST_F(ReadToolCallsTest, ReadTargetGivesThePrecompiledHeadersWithTheirVisibilityAndTheReuse) {
    load();
    ASSERT_TRUE(tools.add_value("core", model::SettingCategory::PrecompileHeaders, "<vector>", model::Visibility::Public)
                    .has_value());
    ASSERT_TRUE(tools.set_precompile_reuse("app", "core").has_value());

    const auto core = text("read_target", R"({"name":"core"})");
    const auto app = text("read_target", R"({"name":"app"})");

    expect_part(core, R"("precompile_headers":[{"branch":null,"configuration":null,"index":0,"value":"<vector>",)"
                      R"("visibility":"public"}])");
    expect_part(core, R"("precompile_reuse":null)");
    expect_part(app, R"("precompile_headers":[])");
    expect_part(app, R"("precompile_reuse":"core")");
}

TEST_F(ReadToolCallsTest, ReadTargetOfAnUnknownTargetIsRefused) {
    load();

    EXPECT_EQ(call("read_target", R"({"name":"nope"})"), std::unexpected("Unknown target nope"));
}

TEST_F(ReadToolCallsTest, ReadVariablesGivesEachEntryInOrderWithItsPendingValue) {
    load();
    ASSERT_TRUE(tools.set_variable("OPT", "ON").has_value());

    EXPECT_EQ(text("read_variables"),
              R"([{"name":"CMAKE_BUILD_TYPE","pending":false,"type":"STRING","value":"Debug"},)"
              R"({"name":"OPT","pending":true,"type":"BOOL","value":"ON"}])");
}

TEST_F(ReadToolCallsTest, ReadPresetsGivesTheNamesOfEachKind) {
    load();

    EXPECT_EQ(text("read_presets"),
              R"({"build":["debug"],"configure":["debug","mine"],"package":[],"test":[],"workflow":[]})");
}

TEST_F(ReadToolCallsTest, ReadPresetGivesTheJsonObjectOfThePresetAsItsFileWritesIt) {
    load();

    EXPECT_EQ(text("read_preset", R"({"kind":"configure","name":"mine"})"),
              R"({"name":"mine","inherits":"debug","cacheVariables":{"B":"1","A":"2"}})");
}

TEST_F(ReadToolCallsTest, ReadPresetOfAnUnknownPresetIsRefused) {
    load();

    EXPECT_EQ(call("read_preset", R"({"kind":"build","name":"mine"})"), std::unexpected("Unknown preset mine"));
}

TEST_F(ReadToolCallsTest, EachReadToolButReadStateWithNoProjectGivesTheRefusalOfTheProjectTools) {
    const auto refusal = tools.project().error();

    EXPECT_EQ(call("read_project"), std::unexpected(refusal));
    EXPECT_EQ(call("read_target", R"({"name":"core"})"), std::unexpected(refusal));
    EXPECT_EQ(call("read_variables"), std::unexpected(refusal));
    EXPECT_EQ(call("read_presets"), std::unexpected(refusal));
    EXPECT_EQ(call("read_preset", R"({"kind":"configure","name":"debug"})"), std::unexpected(refusal));
}
