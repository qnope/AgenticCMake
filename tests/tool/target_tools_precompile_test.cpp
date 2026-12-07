#include <gtest/gtest.h>

#include <expected>
#include <string>
#include <string_view>
#include <utility>

#include "tool/command_stack.h"
#include "tool/edit_commands.h"
#include "tool/precompile_reuse_edits.h"
#include "tool/target_tools.h"

using namespace agentic_cmake::model;
using namespace agentic_cmake::tool;

namespace {

Target target(std::string name, TargetType type) {
    return {.name = std::move(name),
            .type = type,
            .definition_file = "CMakeLists.txt",
            .definition_line = 1,
            .editable = true};
}

// The executable `app` and the static library `core`, which has the precompiled header `<vector>`.
PendingProject sample_pending() {
    auto core = target("core", TargetType::StaticLibrary);
    core.declared.precompile_headers = {
        {.value = "<vector>", .visibility = Visibility::Private, .call = {.file = "CMakeLists.txt", .line = 3}}};
    return {.project = Project{{Directory{.source_path = ".", .targets = {"app", "core"}}},
                               {target("app", TargetType::Executable), core}}};
}

class TargetToolsPrecompileTest : public ::testing::Test {
protected:
    [[nodiscard]] TargetSettings declared(std::string_view name) const {
        return session.pending().project.find_target(name).value().declared;
    }

    // Checks that the result is refused with `message` and that nothing was pushed.
    void expect_refused(const std::expected<void, std::string>& result, const std::string& message) {
        ASSERT_FALSE(result.has_value());
        EXPECT_EQ(result.error(), message);
        EXPECT_FALSE(stack.can_undo());
        EXPECT_EQ(session.pending().project, sample_pending().project);
    }

    CommandStack stack;
    EditSession session{stack, sample_pending()};
    TargetTools tools{session};
};

}  // namespace

TEST_F(TargetToolsPrecompileTest, SetPrecompileReusePushesTheReuseNamedReusePrecompiledHeadersFromOther) {
    const auto result = tools.set_precompile_reuse("app", "core");

    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_EQ(stack.undo_text(), "Reuse precompiled headers from core");
    EXPECT_EQ(session.pending().project, set_precompile_reuse(sample_pending(), "app", "core")->project);
    ASSERT_EQ(declared("app").precompile_reuse.size(), 1U);
    EXPECT_EQ(declared("app").precompile_reuse[0].value, "core");
}

TEST_F(TargetToolsPrecompileTest, RemovePrecompileReusePushesTheRemovalNamedRemovePrecompiledHeadersReuse) {
    ASSERT_TRUE(tools.set_precompile_reuse("app", "core").has_value());

    const auto result = tools.remove_precompile_reuse("app");

    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_EQ(stack.undo_text(), "Remove precompiled headers reuse");
    EXPECT_TRUE(declared("app").precompile_reuse.empty());
}

TEST_F(TargetToolsPrecompileTest, ARefusedReuseIsRefusedWithTheMessageOfTheEditAndPushesNothing) {
    expect_refused(tools.set_precompile_reuse("app", "app"),
                   set_precompile_reuse(sample_pending(), "app", "app").error());
    expect_refused(tools.remove_precompile_reuse("app"), remove_precompile_reuse(sample_pending(), "app").error());
    expect_refused(tools.set_precompile_reuse("missing", "core"), "Unknown target missing");
    expect_refused(tools.remove_precompile_reuse("missing"), "Unknown target missing");
}
