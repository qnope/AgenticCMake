#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "cmake/block_condition.h"
#include "model/fwd_decls.h"

namespace agentic_cmake::model {

// The visibility keyword written before a value; None when there is no keyword (or no visibility at all).
enum class Visibility {
    None,
    Public,
    Private,
    Interface,
};

// Why the app keeps the call of a declared value exactly as written instead of rewriting it.
enum class CallLock {
    None,       // the app may rewrite the call
    Written,    // an argument holds `${`, `$<` or `@`, or the call has a FILE_SET
    Block,      // the call is in an if(), foreach(), while(), function() or macro() body
    OtherFile,  // the call is not in the definition file of its target
};

// The call that writes a declared value: its file, relative to the project root, its first line, its lock.
struct DeclaringCall {
    std::string file{};
    int line = 0;
    CallLock lock = CallLock::None;

    friend bool operator==(const DeclaringCall&, const DeclaringCall&) = default;
};

// The branch of a chain of a target that holds a value: chain is an index in Target::chains, branch an index
// in that chain (0 for the `if`, then the `elseif`s, then the `else`).
struct ChainBranch {
    std::size_t chain = 0;
    std::size_t branch = 0;

    friend bool operator==(const ChainBranch&, const ChainBranch&) = default;
};

// One value of a target setting with its visibility, and the call that declares it (none, an empty file,
// for an effective value); a declared value may be in a branch of a chain of its target and have a
// configuration term (`$<$<CONFIG:…>:value>`).
struct SettingValue {
    std::string value{};
    Visibility visibility = Visibility::None;
    DeclaringCall call{};
    // The branch of the chain that holds the value; none for an unconditional value.
    std::optional<ChainBranch> branch{};
    std::optional<cmake::ConfigurationTerm> configuration{};

    // Two values are equal when they hold the same value with the same visibility, branch and configuration
    // term, wherever they are written.
    friend bool operator==(const SettingValue& left, const SettingValue& right) {
        return left.value == right.value && left.visibility == right.visibility && left.branch == right.branch &&
               left.configuration == right.configuration;
    }
};

// The settings of a target, per category, each in the order of its values.
struct TargetSettings {
    std::vector<SettingValue> links{};
    std::vector<SettingValue> compile_features{};
    std::vector<SettingValue> compile_definitions{};
    std::vector<SettingValue> include_directories{};
    std::vector<SettingValue> compile_options{};
    std::vector<SettingValue> sources{};
    // The names of the ALIAS targets of the target, each declared by its add_library or add_executable call.
    std::vector<SettingValue> aliases{};
    // The files declared by qt_add_resources(<target> ... FILES ...), apart from the sources.
    std::vector<SettingValue> resources{};
    // The headers declared by target_precompile_headers(<target> <visibility> <header>...).
    std::vector<SettingValue> precompile_headers{};
    // The target named by target_precompile_headers(<target> REUSE_FROM <other>): at most one value, without
    // visibility.
    std::vector<SettingValue> precompile_reuse{};

    friend bool operator==(const TargetSettings&, const TargetSettings&) = default;
};

}  // namespace agentic_cmake::model
