#include <gtest/gtest.h>

#include "cmake/cmake_cache.h"
#include "gui/variable_delegate.h"
#include "model/variables_model.h"

using namespace agentic_cmake;
using gui::EditorKind;
using model::VariablesModel;

TEST(VariableDelegate, EditorKindFollowsTheEntry) {
    const VariablesModel model({{.name = "CMAKE_BUILD_TYPE", .type = "STRING", .value = "Debug",
                                 .strings = {"Debug", "Release"}},
                                {.name = "NAME", .type = "STRING", .value = "a b"},
                                {.name = "WITH_TESTS", .type = "BOOL", .value = "ON"}});
    EXPECT_EQ(gui::editor_kind(model.index(0, VariablesModel::ValueColumn)), EditorKind::Choices);
    EXPECT_EQ(gui::editor_kind(model.index(1, VariablesModel::ValueColumn)), EditorKind::Text);
    EXPECT_EQ(gui::editor_kind(model.index(2, VariablesModel::ValueColumn)), EditorKind::None);
    EXPECT_EQ(gui::editor_kind(model.index(1, 0)), EditorKind::None);
}
