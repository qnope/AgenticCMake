#include <gtest/gtest.h>

#include <expected>
#include <optional>
#include <string>
#include <vector>

#include "presets/preset_edits.h"
#include "presets/preset_references.h"
#include "tool/command_stack.h"
#include "tool/preset_tools.h"

using namespace agentic_cmake::tool;
using agentic_cmake::presets::FieldChange;
using agentic_cmake::presets::Json;
using agentic_cmake::presets::PresetKind;
namespace presets = agentic_cmake::presets;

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
  ]
}
)";

// CMakePresets.json in memory: its text (nullopt when there is no file), and whether it can be written.
struct MemoryFile {
    PresetsText text = OriginalText;
    bool writable = true;

    PresetsStorage storage() {
        return PresetsStorage{.read = [this]() -> std::expected<PresetsText, std::string> { return text; },
                              .write = [this](const PresetsText& new_text) -> std::expected<void, std::string> {
                                  if (!writable) {
                                      return std::unexpected{std::string{"Cannot write CMakePresets.json"}};
                                  }
                                  text = new_text;
                                  return {};
                              }};
    }
};

// The tools on a file; `changes` counts the calls of the presets-changed callback, and `text_at_changes` keeps
// the text of the file at each call, to show that the callback runs after the write.
struct PresetToolsTest : ::testing::Test {
    MemoryFile file;
    CommandStack stack;
    int changes = 0;
    std::vector<PresetsText> text_at_changes;
    PresetTools tools{stack, file.storage(), [this] {
                          ++changes;
                          text_at_changes.push_back(file.text);
                      }};

    // Refused tools change nothing.
    void expect_unchanged(const PresetsText& text_before) const {
        EXPECT_EQ(file.text, text_before);
        EXPECT_FALSE(stack.can_undo());
        EXPECT_EQ(changes, 0);
    }
};

FieldChange set_binary_dir(std::string preset, std::string value) {
    return FieldChange{
        .kind = PresetKind::Configure, .preset = std::move(preset), .path = {"binaryDir"}, .value = Json(std::move(value))};
}

}  // namespace

TEST_F(PresetToolsTest, AddPresetWithNoFileWritesThePresetAndItsUndoRemovesTheFile) {
    file.text = std::nullopt;

    ASSERT_TRUE(tools.add_preset(PresetKind::Configure, "dev"));

    EXPECT_EQ(file.text, *presets::add_preset("", PresetKind::Configure, "dev"));
    EXPECT_EQ(changes, 1);
    EXPECT_EQ(text_at_changes.back(), file.text);
    EXPECT_EQ(stack.undo_text(), "Add preset dev");

    stack.undo();
    EXPECT_EQ(file.text, std::nullopt);
    EXPECT_EQ(changes, 2);
    EXPECT_EQ(text_at_changes.back(), std::nullopt);
}

TEST_F(PresetToolsTest, RenamePresetWritesTheRenameAndIsUndoable) {
    ASSERT_TRUE(tools.rename_preset(PresetKind::Configure, "debug", "dev"));

    EXPECT_EQ(file.text, *presets::rename_preset(OriginalText, PresetKind::Configure, "debug", "dev"));
    EXPECT_EQ(stack.undo_text(), "Rename preset debug to dev");
    EXPECT_EQ(changes, 1);

    stack.undo();
    EXPECT_EQ(file.text, OriginalText);
}

TEST_F(PresetToolsTest, RemovePresetWritesTheDeletionAndIsUndoable) {
    ASSERT_TRUE(tools.remove_preset(PresetKind::Configure, "release"));

    EXPECT_EQ(file.text, *presets::delete_preset(OriginalText, PresetKind::Configure, "release"));
    EXPECT_EQ(stack.undo_text(), "Delete preset release");
    EXPECT_EQ(changes, 1);

    stack.undo();
    EXPECT_EQ(file.text, OriginalText);
}

TEST_F(PresetToolsTest, SetPresetFieldWritesTheFieldAndIsUndoable) {
    const auto change = set_binary_dir("debug", "out/debug");

    ASSERT_TRUE(tools.set_preset_field(change));

    EXPECT_EQ(file.text, *presets::apply_field_change(OriginalText, change));
    EXPECT_EQ(stack.undo_text(), "Change binaryDir of debug");
    EXPECT_EQ(changes, 1);

    stack.undo();
    EXPECT_EQ(file.text, OriginalText);
}

TEST_F(PresetToolsTest, AddSetFieldRenameOnNoFileGiveOnePresetAndThreeUndosRemoveTheFile) {
    file.text = std::nullopt;

    ASSERT_TRUE(tools.add_preset(PresetKind::Configure, "dev"));
    ASSERT_TRUE(tools.set_preset_field(set_binary_dir("dev", "out/dev")));
    ASSERT_TRUE(tools.rename_preset(PresetKind::Configure, "dev", "debug"));

    const auto added = *presets::add_preset("", PresetKind::Configure, "dev");
    const auto with_dir = *presets::apply_field_change(added, set_binary_dir("dev", "out/dev"));
    EXPECT_EQ(file.text, *presets::rename_preset(with_dir, PresetKind::Configure, "dev", "debug"));
    EXPECT_EQ(changes, 3);

    stack.undo();
    stack.undo();
    stack.undo();
    EXPECT_EQ(file.text, std::nullopt);
    EXPECT_FALSE(stack.can_undo());
}

TEST_F(PresetToolsTest, AddPresetWithAUsedNameIsRefusedWithTheMessage) {
    const auto result = tools.add_preset(PresetKind::Configure, "debug");

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error(), presets::add_preset(OriginalText, PresetKind::Configure, "debug").error());
    expect_unchanged(OriginalText);
}

TEST_F(PresetToolsTest, RemoveOfAnUnknownPresetIsRefusedWithTheMessage) {
    const auto result = tools.remove_preset(PresetKind::Configure, "nope");

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error(), presets::delete_preset(OriginalText, PresetKind::Configure, "nope").error());
    expect_unchanged(OriginalText);
}

TEST_F(PresetToolsTest, AFileThatCannotBeWrittenIsRefusedWithItsError) {
    file.writable = false;

    const auto result = tools.add_preset(PresetKind::Configure, "dev");

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error(), "Cannot write CMakePresets.json");
    expect_unchanged(OriginalText);
}
