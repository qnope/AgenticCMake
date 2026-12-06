#pragma once

#include <algorithm>
#include <string>
#include <string_view>
#include <utility>

#include "cmake/block_condition.h"
#include "model/pending_project.h"
#include "model/project.h"

namespace option_test {

using namespace agentic_cmake;

inline cmake::BlockCondition san(bool negated = false) {
    return {.option = cmake::OptionTerm{.name = "ENABLE_SAN", .negated = negated}};
}

inline cmake::BlockCondition msvc(bool negated = false) {
    return {.compiler = cmake::CompilerTerm{.compilers = {cmake::Compiler::Msvc}, .negated = negated}};
}

inline cmake::BlockCondition san_and_not_msvc() {
    auto condition = san();
    condition.compiler = msvc(true).compiler;
    return condition;
}

inline model::SettingValue value_in(std::string value, std::optional<model::ChainBranch> branch) {
    return {.value = std::move(value),
            .visibility = model::Visibility::Private,
            .call = {.file = "CMakeLists.txt", .line = 20},
            .branch = branch};
}

inline model::ChainBranch branch(std::size_t chain, std::size_t index) {
    return {.chain = chain, .branch = index};
}

// `app` has three chains: `if(ENABLE_SAN)` (link asan) `else()` (-O2); `if(ENABLE_SAN AND NOT MSVC)`
// (-fsanitize=address); `if(MSVC)` (/W4) `elseif(ENABLE_SAN)` (-Wall) `else()` (-Wextra); plus the unconditional
// source main.cpp. `core` uses no option. The directory `tests` has the condition ENABLE_SAN, `docs` the
// condition `NOT ENABLE_SAN AND WIN32`, `src` none. ENABLE_SAN is editable, LOCKED is not.
inline model::PendingProject sample_pending() {
    model::Target app{.name = "app", .type = model::TargetType::Executable, .directory = 0, .editable = true};
    app.chains = {{san(), std::nullopt}, {san_and_not_msvc()}, {msvc(), san(), std::nullopt}};
    app.declared.sources = {value_in("main.cpp", std::nullopt)};
    app.declared.links = {value_in("asan", branch(0, 0))};
    app.declared.compile_options = {value_in("-O2", branch(0, 1)), value_in("-fsanitize=address", branch(1, 0)),
                                    value_in("/W4", branch(2, 0)), value_in("-Wall", branch(2, 1)),
                                    value_in("-Wextra", branch(2, 2))};
    model::Target core{.name = "core", .type = model::TargetType::StaticLibrary, .directory = 0, .editable = true};
    core.chains = {{msvc()}};
    core.declared.compile_options = {value_in("/W4", branch(0, 0))};
    auto docs_condition = san(true);
    docs_condition.platform = cmake::PlatformTerm{.platforms = {cmake::Platform::Windows}};
    std::vector<model::Directory> directories{
        {.source_path = ".", .subdirectories = {1, 2, 3}, .targets = {"app", "core"}, .condition_editable = true},
        {.source_path = "tests", .parent = 0, .condition = san(), .condition_editable = true},
        {.source_path = "docs", .parent = 0, .condition = docs_condition, .condition_editable = true},
        {.source_path = "src", .parent = 0, .condition_editable = true},
    };
    std::vector<model::DeclaredOption> options{
        {.name = "ENABLE_SAN", .help = "Sanitizers", .file = "CMakeLists.txt", .line = 5, .editable = true},
        {.name = "LOCKED", .help = "Locked", .default_on = true, .file = "CMakeLists.txt", .line = 6},
    };
    return model::PendingProject{.project = model::Project{std::move(directories), {app, core}, {}, {}, {}, options}};
}

inline const model::Target& target_of(const model::PendingProject& pending, std::string_view name) {
    const auto& targets = pending.project.targets();
    return *std::ranges::find(targets, name, &model::Target::name);
}

inline const model::Directory& directory_of(const model::PendingProject& pending, std::string_view path) {
    const auto& directories = pending.project.directories();
    return *std::ranges::find(directories, path, &model::Directory::source_path);
}

}  // namespace option_test
