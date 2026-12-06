#pragma once

#include <gtest/gtest.h>

#include <cstddef>
#include <expected>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include "cmake/block_condition.h"
#include "model/pending_project.h"
#include "model/project.h"
#include "option_test_project.h"
#include "tool/command_stack.h"
#include "tool/edit_commands.h"

namespace pending_snapshot {

using namespace agentic_cmake;

// Everything a condition or option edit may change in a pending project, comparable as a whole: undo must give
// it back exactly.
struct Snapshot {
    using DirectoryFields = std::tuple<std::string, std::vector<std::size_t>, std::vector<std::string>,
                                       std::optional<cmake::BlockCondition>, bool>;
    using TargetFields = std::tuple<std::string, model::TargetType, model::TargetSettings,
                                    std::vector<cmake::ChainConditions>, std::vector<model::ChainLines>>;
    using Calls = std::vector<std::vector<model::DeclaringCall>>;

    std::vector<DirectoryFields> directories{};
    std::vector<TargetFields> targets{};
    // Per target, the declaring call of each declared value (SettingValue::operator== does not compare it).
    Calls calls{};
    std::vector<model::DeclaredOption> options{};
    std::vector<model::LinkedPackage> packages{};
    std::set<std::string, std::less<>> changed_targets{};
    std::set<std::string, std::less<>> changed_directories{};
    std::vector<std::string> sources_to_create{};

    friend bool operator==(const Snapshot&, const Snapshot&) = default;
};

inline std::vector<model::DeclaringCall> declaring_calls(const model::TargetSettings& settings) {
    std::vector<model::DeclaringCall> calls;
    for (const auto* values : {&settings.sources, &settings.include_directories, &settings.compile_definitions,
                               &settings.compile_options, &settings.compile_features, &settings.links}) {
        for (const auto& value : *values) {
            calls.push_back(value.call);
        }
    }
    return calls;
}

inline Snapshot snapshot(const model::PendingProject& pending) {
    Snapshot result{.options = pending.project.options(),
                    .packages = pending.packages,
                    .changed_targets = pending.changed_targets,
                    .changed_directories = pending.changed_directories,
                    .sources_to_create = pending.sources_to_create};
    for (const auto& directory : pending.project.directories()) {
        result.directories.emplace_back(directory.source_path, directory.subdirectories, directory.targets,
                                        directory.condition, directory.condition_editable);
    }
    for (const auto& target : pending.project.targets()) {
        result.targets.emplace_back(target.name, target.type, target.declared, target.chains, target.chain_lines);
        result.calls.push_back(declaring_calls(target.declared));
    }
    return result;
}

// An edit session on the project of option_test_project.h, with the checks of a tool that pushes an edit.
class EditToolsTest : public ::testing::Test {
protected:
    // Checks that `result` pushed one command named `text` giving `expected`, that undo gives back the project
    // as before and that redo applies the edit again.
    void expect_pushed(const std::expected<void, std::string>& result, const std::string& text,
                       const model::EditResult& expected) {
        ASSERT_TRUE(result.has_value()) << result.error();
        ASSERT_TRUE(expected.has_value()) << expected.error();
        EXPECT_EQ(stack.undo_text(), text);
        EXPECT_EQ(snapshot(session.pending()), snapshot(*expected));
        stack.undo();
        EXPECT_FALSE(stack.can_undo());
        EXPECT_EQ(snapshot(session.pending()), snapshot(before));
        stack.redo();
        EXPECT_EQ(snapshot(session.pending()), snapshot(*expected));
    }

    // Checks that `result` is refused with `message` and that nothing was pushed or changed.
    void expect_refused(const std::expected<void, std::string>& result, const std::string& message) {
        ASSERT_FALSE(result.has_value());
        EXPECT_EQ(result.error(), message);
        EXPECT_FALSE(stack.can_undo());
        EXPECT_EQ(snapshot(session.pending()), snapshot(before));
    }

    const model::PendingProject before = option_test::sample_pending();
    tool::CommandStack stack;
    tool::EditSession session{stack, before};
};

}  // namespace pending_snapshot
