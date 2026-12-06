#include <gtest/gtest.h>

#include <expected>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "temp_folder.h"
#include "presets/cache_variable_edit.h"
#include "presets/preset_edits.h"
#include "presets/preset_references.h"
#include "presets/presets_file.h"
#include "tool/command_stack.h"
#include "tool/preset_commands.h"

using namespace agentic_cmake::model;
using namespace agentic_cmake::tool;
using agentic_cmake::presets::CacheVariable;
using agentic_cmake::presets::CacheVariableChange;
using agentic_cmake::presets::FieldChange;
using agentic_cmake::presets::Json;
using agentic_cmake::presets::PresetKind;

namespace {

const std::string OriginalText = R"({
  "version": 6,
  "configurePresets": [
    {
      "name": "debug",
      "binaryDir": "${sourceDir}/build/debug"
    },
    {
      "name": "release",
      "binaryDir": "${sourceDir}/build/release"
    }
  ],
  "buildPresets": [
    {
      "name": "debug",
      "configurePreset": "debug"
    }
  ]
}
)";

// CMakePresets.json in memory: its text (nullopt when there is no file), and whether it can be written.
struct MemoryFile {
    std::optional<std::string> text = OriginalText;
    bool writable = true;
    int writes = 0;

    PresetsStorage storage() {
        return PresetsStorage{
            .read = [this]() -> std::expected<std::optional<std::string>, std::string> { return text; },
            .write = [this](const std::optional<std::string>& new_text) -> std::expected<void, std::string> {
                if (!writable) {
                    return std::unexpected{std::string{"Cannot write CMakePresets.json"}};
                }
                text = new_text;
                ++writes;
                return {};
            }};
    }
};

struct PresetCommandsTest : ::testing::Test {
    MemoryFile file;
    CommandStack stack;
    int changes = 0;
    PresetEditor editor{stack, file.storage(), [this] { ++changes; }};
};

FieldChange set_binary_dir(std::string preset, std::string value) {
    return FieldChange{.kind = PresetKind::Configure,
                       .preset = std::move(preset),
                       .path = {"binaryDir"},
                       .value = Json(std::move(value))};
}

} // namespace

TEST_F(PresetCommandsTest, FieldEditWritesTheFileAndPushesANamedCommand) {
    const auto change = set_binary_dir("debug", "out/debug");

    ASSERT_TRUE(editor.set_field(change));

    EXPECT_EQ(file.text, *agentic_cmake::presets::apply_field_change(OriginalText, change));
    EXPECT_EQ(stack.undo_text(), "Change binaryDir of debug");
    EXPECT_EQ(changes, 1);
}

TEST_F(PresetCommandsTest, NewPresetWritesTheFileAndPushesANamedCommand) {
    ASSERT_TRUE(editor.add(PresetKind::Test, "unit"));

    EXPECT_EQ(file.text, *agentic_cmake::presets::add_preset(OriginalText, PresetKind::Test, "unit"));
    EXPECT_EQ(stack.undo_text(), "Add preset unit");
    EXPECT_EQ(changes, 1);
}

TEST_F(PresetCommandsTest, RenameWritesTheFileAndPushesANamedCommand) {
    ASSERT_TRUE(editor.rename(PresetKind::Configure, "debug", "dev"));

    EXPECT_EQ(file.text,
              *agentic_cmake::presets::rename_preset(OriginalText, PresetKind::Configure, "debug", "dev"));
    EXPECT_EQ(stack.undo_text(), "Rename preset debug to dev");
    EXPECT_EQ(changes, 1);
}

TEST_F(PresetCommandsTest, DeleteWritesTheFileAndPushesANamedCommand) {
    ASSERT_TRUE(editor.remove(PresetKind::Configure, "release"));

    EXPECT_EQ(file.text, *agentic_cmake::presets::delete_preset(OriginalText, PresetKind::Configure, "release"));
    EXPECT_EQ(stack.undo_text(), "Delete preset release");
    EXPECT_EQ(changes, 1);
}

TEST_F(PresetCommandsTest, UndoWritesTheTextBeforeAndRedoTheTextAfter) {
    ASSERT_TRUE(editor.rename(PresetKind::Configure, "release", "ship"));
    const auto after = file.text;

    stack.undo();
    EXPECT_EQ(file.text, OriginalText);
    EXPECT_EQ(changes, 2);

    stack.redo();
    EXPECT_EQ(file.text, after);
    EXPECT_EQ(changes, 3);
}

TEST_F(PresetCommandsTest, EachEditStartsFromTheCurrentText) {
    ASSERT_TRUE(editor.rename(PresetKind::Configure, "debug", "dev"));
    ASSERT_TRUE(editor.set_field(set_binary_dir("dev", "out/dev")));

    stack.undo();
    EXPECT_EQ(file.text,
              *agentic_cmake::presets::rename_preset(OriginalText, PresetKind::Configure, "debug", "dev"));
}

TEST_F(PresetCommandsTest, AFileThatCannotBeWrittenPushesNothingAndGivesTheError) {
    file.writable = false;

    const auto result = editor.remove(PresetKind::Configure, "release");

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error(), "Cannot write CMakePresets.json");
    EXPECT_FALSE(stack.can_undo());
    EXPECT_EQ(file.text, OriginalText);
    EXPECT_EQ(changes, 0);
}

TEST_F(PresetCommandsTest, ARefusedEditPushesNothingAndGivesItsMessage) {
    const auto result = editor.rename(PresetKind::Configure, "debug", "release");

    ASSERT_FALSE(result);
    EXPECT_FALSE(result.error().empty());
    EXPECT_FALSE(stack.can_undo());
    EXPECT_EQ(file.writes, 0);
    EXPECT_EQ(changes, 0);
}

TEST_F(PresetCommandsTest, AnUndoThatCannotWriteGivesTheErrorToTheHandler) {
    std::vector<std::string> errors;
    PresetEditor reporting{stack, file.storage(), [this] { ++changes; },
                           [&errors](const std::string& error) { errors.push_back(error); }};
    ASSERT_TRUE(reporting.remove(PresetKind::Configure, "release"));
    file.writable = false;

    stack.undo();

    EXPECT_EQ(errors, std::vector<std::string>{"Cannot write CMakePresets.json"});
}

TEST_F(PresetCommandsTest, UndoOfAnEditThatCreatedTheFileRemovesItAndRedoWritesItAgain) {
    file.text = std::nullopt;
    ASSERT_TRUE(editor.add(PresetKind::Configure, "dev"));
    const auto created = file.text;
    ASSERT_TRUE(created);

    stack.undo();
    EXPECT_EQ(file.text, std::nullopt);
    EXPECT_EQ(changes, 2);

    stack.redo();
    EXPECT_EQ(file.text, created);
    EXPECT_EQ(changes, 3);
}

namespace {

const std::string CacheText = R"({
  "version": 6,
  "configurePresets": [
    {
      "name": "dev",
      "cacheVariables": {
        "CMAKE_BUILD_TYPE": "Debug"
      },
      "binaryDir": "build/dev"
    }
  ]
}
)";

CacheVariableChange dev_change(std::string old_name, std::string name, std::optional<std::string> type,
                               std::string value) {
    return CacheVariableChange{
        .preset = "dev",
        .old_name = std::move(old_name),
        .variable = CacheVariable{.name = std::move(name), .type = std::move(type), .value = std::move(value)}};
}

struct CacheVariableCommandsTest : PresetCommandsTest {
    CacheVariableCommandsTest() { file.text = CacheText; }

    // Checks that `change` wrote its rewrite once, pushed `command`, and that undo and redo write back the
    // text before and after.
    void expect_one_undoable_write(const CacheVariableChange& change, const std::string& command) {
        const auto expected = agentic_cmake::presets::set_cache_variable(CacheText, change);
        ASSERT_TRUE(expected) << expected.error();
        EXPECT_EQ(file.text, *expected);
        EXPECT_EQ(file.writes, 1);
        EXPECT_EQ(stack.undo_text(), command);

        stack.undo();
        EXPECT_EQ(file.text, CacheText);
        EXPECT_FALSE(stack.can_undo());
        stack.redo();
        EXPECT_EQ(file.text, *expected);
    }
};

} // namespace

TEST_F(CacheVariableCommandsTest, AnAddWritesOnceAndPushesAnUndoableCommand) {
    const auto change = dev_change("", "SHARED", "BOOL", "ON");

    ASSERT_TRUE(editor.set_cache_variable(change));

    expect_one_undoable_write(change, "Add cache variable SHARED");
}

TEST_F(CacheVariableCommandsTest, AnEditWritesOnceAndPushesAnUndoableCommand) {
    const auto change = dev_change("CMAKE_BUILD_TYPE", "CMAKE_BUILD_TYPE", std::nullopt, "Release");

    ASSERT_TRUE(editor.set_cache_variable(change));

    expect_one_undoable_write(change, "Edit cache variable CMAKE_BUILD_TYPE");
}

TEST_F(CacheVariableCommandsTest, ARenameWritesOnceAndPushesAnUndoableCommand) {
    const auto change = dev_change("CMAKE_BUILD_TYPE", "MY_TYPE", "STRING", "Release");

    ASSERT_TRUE(editor.set_cache_variable(change));

    EXPECT_NE(file.text->find(R"("MY_TYPE": {)"), std::string::npos);
    expect_one_undoable_write(change, "Rename cache variable CMAKE_BUILD_TYPE to MY_TYPE");
}

TEST_F(CacheVariableCommandsTest, ARefusedEditPushesNothingAndGivesItsMessage) {
    const auto result = editor.set_cache_variable(dev_change("MISSING", "X", std::nullopt, "1"));

    ASSERT_FALSE(result);
    EXPECT_NE(result.error().find("MISSING"), std::string::npos) << result.error();
    EXPECT_FALSE(stack.can_undo());
    EXPECT_EQ(file.writes, 0);
    EXPECT_EQ(changes, 0);
}

TEST_F(CacheVariableCommandsTest, ARemovalRemovesTheEntryAndItsEmptiedCacheVariables) {
    ASSERT_TRUE(editor.remove_cache_variable("dev", "CMAKE_BUILD_TYPE"));

    EXPECT_EQ(file.text, R"({
  "version": 6,
  "configurePresets": [
    {
      "name": "dev",
      "binaryDir": "build/dev"
    }
  ]
}
)");
    EXPECT_EQ(file.writes, 1);
    EXPECT_EQ(stack.undo_text(), "Remove cache variable CMAKE_BUILD_TYPE");

    stack.undo();
    EXPECT_EQ(file.text, CacheText);
}

TEST_F(CacheVariableCommandsTest, ARefusedRemovalPushesNothingAndGivesItsMessage) {
    const auto result = editor.remove_cache_variable("dev", "MISSING");

    ASSERT_FALSE(result);
    EXPECT_FALSE(result.error().empty());
    EXPECT_FALSE(stack.can_undo());
    EXPECT_EQ(file.writes, 0);
}

namespace {

// The folder of the test, named after it, holding CMakePresets.json with OriginalText.
std::filesystem::path test_folder() {
    const auto* info = ::testing::UnitTest::GetInstance()->current_test_info();
    const auto folder =
        agentic_cmake::tests::process_temp_folder() / "preset_commands_test" / info->name();
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    std::ofstream{folder / "CMakePresets.json", std::ios::binary} << OriginalText;
    return folder;
}

std::string read_text(const std::filesystem::path& file) {
    std::ifstream stream{file, std::ios::binary};
    std::ostringstream text;
    text << stream.rdbuf();
    return text.str();
}

} // namespace

TEST(PresetCommandsDisk, EditsAreWrittenUndoneAndRedone) {
    const auto file = test_folder() / "CMakePresets.json";
    CommandStack stack;
    int changes = 0;
    PresetEditor editor{stack, disk_presets_storage(file), [&changes] { ++changes; }};

    ASSERT_TRUE(editor.rename(PresetKind::Configure, "debug", "dev"));
    const auto renamed = read_text(file);
    EXPECT_NE(renamed, OriginalText);
    ASSERT_TRUE(editor.set_field(set_binary_dir("dev", "out/dev")));
    ASSERT_TRUE(editor.remove(PresetKind::Configure, "release"));
    const auto last = read_text(file);
    EXPECT_NE(last, renamed);

    stack.undo();
    stack.undo();
    EXPECT_EQ(read_text(file), renamed);
    stack.undo();
    EXPECT_EQ(read_text(file), OriginalText);

    stack.redo();
    stack.redo();
    stack.redo();
    EXPECT_EQ(read_text(file), last);
    EXPECT_EQ(changes, 9);
}

TEST(PresetCommandsDisk, AFileThatCannotBeWrittenPushesNothingAndGivesTheError) {
    // A directory in place of CMakePresets.json: it can be neither read as a file nor written.
    const auto folder = test_folder();
    const auto file = folder / "locked" / "CMakePresets.json";
    std::filesystem::create_directories(file);
    CommandStack stack;
    PresetEditor editor{stack, disk_presets_storage(file), [] {}};

    const auto result = editor.add(PresetKind::Configure, "extra");

    ASSERT_FALSE(result);
    EXPECT_NE(result.error().find("CMakePresets.json"), std::string::npos);
    EXPECT_FALSE(stack.can_undo());
}

TEST(PresetCommandsDisk, AMissingFileIsReadAsEmpty) {
    const auto file = test_folder() / "new" / "CMakePresets.json";
    std::filesystem::create_directories(file.parent_path());
    CommandStack stack;
    PresetEditor editor{stack, disk_presets_storage(file), [] {}};

    ASSERT_TRUE(editor.add(PresetKind::Configure, "default"));

    EXPECT_EQ(read_text(file), *agentic_cmake::presets::add_preset("", PresetKind::Configure, "default"));
}

TEST(PresetCommandsDisk, UndoOfAnEditThatCreatedTheFileDeletesItAndRedoWritesItAgain) {
    const auto file = test_folder() / "created" / "CMakePresets.json";
    std::filesystem::create_directories(file.parent_path());
    CommandStack stack;
    PresetEditor editor{stack, disk_presets_storage(file), [] {}};
    ASSERT_TRUE(editor.add(PresetKind::Configure, "dev"));
    const auto created = read_text(file);

    stack.undo();
    EXPECT_FALSE(std::filesystem::exists(file));

    stack.redo();
    EXPECT_EQ(read_text(file), created);
}
