#include <expected>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "gui/presets_controller.h"
#include "model/project.h"
#include "presets/preset_edits.h"
#include "tool/preset_commands.h"
#include "tool/project_tools.h"

using namespace agentic_cmake;
using presets::PresetKind;

namespace {

const std::string PresetsJson = R"({
  "version": 6,
  "configurePresets": [
    {
      "name": "debug"
    }
  ]
}
)";

// Headless: the controller is not created; it wires the hooks to the Presets panel and its details panel, as here.
struct PresetEditHooksTest : testing::Test {
    PresetEditHooksTest() {
        tools.loaded({.kind = tool::LoadKind::Open,
                      .project = model::Project{{model::Directory{.source_path = "."}}, {}},
                      .source_folder = "/demo"});
    }

    tool::PresetsStorageFactory memory_files() {
        return [this](const std::filesystem::path& file) {
            return tool::PresetsStorage{
                .read = [this, file]() -> std::expected<tool::PresetsText, std::string> {
                    const auto found = files.find(file);
                    return found == files.end() ? tool::PresetsText{} : found->second;
                },
                .write = [this, file](const tool::PresetsText& text) -> std::expected<void, std::string> {
                    files[file] = text;
                    return {};
                }};
        };
    }

    [[nodiscard]] std::vector<std::string> configure_presets() const {
        return tools.presets().value().at(PresetKind::Configure);
    }

    std::map<std::filesystem::path, tool::PresetsText> files{{"/demo/CMakePresets.json", PresetsJson}};
    std::vector<std::string> errors;
    tool::ProjectTools tools{{}, memory_files()};
    gui::PresetEditHooks hooks =
        gui::preset_edit_hooks(tools, [this](const std::string& error) { errors.push_back(error); });
};

}  // namespace

TEST_F(PresetEditHooksTest, AddingAPresetGoesThroughTheToolsAndIsUndoneByThem) {
    hooks.add(PresetKind::Configure, "ci");

    EXPECT_EQ(configure_presets(), (std::vector<std::string>{"debug", "ci"}));
    ASSERT_TRUE(tools.undo().has_value());
    EXPECT_EQ(configure_presets(), (std::vector<std::string>{"debug"}));
    EXPECT_TRUE(errors.empty());
}

TEST_F(PresetEditHooksTest, RenamingRemovingAndChangingAFieldGoThroughTheTools) {
    hooks.rename(PresetKind::Configure, "debug", "dev");
    EXPECT_EQ(configure_presets(), (std::vector<std::string>{"dev"}));

    hooks.set_field({.kind = PresetKind::Configure, .preset = "dev", .path = {"binaryDir"}, .value = "out"});
    EXPECT_EQ(tools.preset(PresetKind::Configure, "dev").value().value("binaryDir", ""), "out");

    hooks.remove(PresetKind::Configure, "dev");
    EXPECT_TRUE(configure_presets().empty());

    ASSERT_TRUE(tools.undo().has_value());
    ASSERT_TRUE(tools.undo().has_value());
    ASSERT_TRUE(tools.undo().has_value());
    EXPECT_EQ(configure_presets(), (std::vector<std::string>{"debug"}));
}

TEST_F(PresetEditHooksTest, ARefusedEditGivesItsMessage) {
    hooks.add(PresetKind::Configure, "debug");

    ASSERT_EQ(errors.size(), 1U);
    EXPECT_FALSE(errors.front().empty());
    EXPECT_EQ(tools.state().undo_text, "");
}
