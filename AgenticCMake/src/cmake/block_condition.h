#pragma once

#include <cstddef>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "cmake/fwd_decls.h"

namespace agentic_cmake::cmake {

// The C++ compilers a block condition can test, written `MSVC` or
// `CMAKE_CXX_COMPILER_ID STREQUAL "<id>"`.
enum class Compiler { Msvc, Gnu, Clang, AppleClang, IntelLlvm };

// The platforms a block condition can test, written `WIN32`, `APPLE` and `LINUX`.
enum class Platform { Windows, Apple, Linux };

// The build configurations a configuration term can test.
enum class Configuration { Debug, Release, RelWithDebInfo, MinSizeRel };

// A declared `option()` tested by a block condition, maybe negated.
struct OptionTerm {
    std::string name{};
    bool negated = false;

    bool operator==(const OptionTerm&) const = default;
};

// One of several compilers, maybe negated.
struct CompilerTerm {
    std::set<Compiler> compilers{};
    bool negated = false;

    bool operator==(const CompilerTerm&) const = default;
};

// One of several platforms, maybe negated.
struct PlatformTerm {
    std::set<Platform> platforms{};
    bool negated = false;

    bool operator==(const PlatformTerm&) const = default;
};

// The condition of an `if()` / `elseif()` branch: its terms combined with `AND`.
struct BlockCondition {
    std::optional<OptionTerm> option{};
    std::optional<CompilerTerm> compiler{};
    std::optional<PlatformTerm> platform{};

    bool operator==(const BlockCondition&) const = default;
};

// One of several configurations, maybe negated: written as a generator expression.
struct ConfigurationTerm {
    std::set<Configuration> configurations{};
    bool negated = false;

    bool operator==(const ConfigurationTerm&) const = default;
};

// A value of a call with its configuration term, if any.
struct ConfiguredValue {
    std::string value{};
    std::optional<ConfigurationTerm> configuration{};

    bool operator==(const ConfiguredValue&) const = default;
};

// The conditions of the branches of a chain: the `if`, the `elseif`s, then the `else` (no condition).
using ChainConditions = std::vector<std::optional<BlockCondition>>;

// Names of the declared options.
using OptionNames = std::set<std::string, std::less<>>;

// The `if()` argument text of `condition`: option, compiler, platform, joined by ` AND `.
std::string block_condition_text(const BlockCondition& condition);

// The condition of `if(arguments)` when they are written as `block_condition_text` writes them
// (terms and alternatives in any order, the compiler id quoted or not), a bare name being an option
// only when it is in `declared_options`; no condition for any other argument list.
std::optional<BlockCondition> parse_block_condition(const std::vector<Argument>& arguments,
                                                    const OptionNames& declared_options);

// The value as written in a call: `$<$<CONFIG:…>:value>`, `$<$<NOT:$<CONFIG:…>>:value>`, or the
// bare value without configuration term.
std::string configured_value_text(const ConfiguredValue& value);

// The value and configuration term of a text written by `configured_value_text`; any other text is
// the value with no configuration term.
ConfiguredValue read_configured_value(std::string_view text);

// The real condition of a value of branch `branch` of `chain` (no branch: unconditional) with the
// configuration term `configuration`, as shown in the Condition column; empty with no condition.
std::string condition_column_text(const ChainConditions& chain, std::optional<std::size_t> branch,
                                  const std::optional<ConfigurationTerm>& configuration);

}  // namespace agentic_cmake::cmake
