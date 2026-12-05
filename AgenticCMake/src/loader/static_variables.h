#pragma once

#include <cstddef>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "cmake/command_parser.h"
#include "cmake/condition.h"
#include "cmake/variable_expansion.h"

namespace agentic_cmake::loader {

// The value that the static reader gives CMAKE_SOURCE_DIR: it knows no real folder, only paths relative
// to the root, so a path made from it is no real path.
inline constexpr std::string_view SourceRootPlaceholder = "/static-reader-source";

// Where the static reader is: the variables in scope, the names among them that hold a normal (not
// cache) value, the names known undefined because `unset(NAME CACHE)` removed their only value, the
// names whose value cannot be known without cmake (an undecided branch changed them), the cache that
// every directory shares (an entry without value when an undecided branch may have changed it), the
// directory (index in ReadState::directories) and its path relative to the project root, the file read,
// whether a condition that cannot be decided without cmake guards the commands read, and what the
// directory gives its parent directory with PARENT_SCOPE: a value, an unset (no value), or an unknown.
// The {} initializers let designated initializers omit fields without -Wmissing-field-initializers.
struct Scope {
    cmake::Variables variables{};
    cmake::VariableNames normal_names{};
    cmake::VariableNames undefined_names{};
    cmake::VariableNames unknown_names{};
    std::map<std::string, std::optional<std::string>, std::less<>> cache{};
    std::size_t directory = 0;
    std::string directory_path{};
    std::string list_file{};
    bool conditional = false;
    // True inside an if(), foreach(), while(), function() or macro() body of the file being read.
    bool in_block = false;
    std::map<std::string, std::optional<std::string>, std::less<>> parent_values{};
    cmake::VariableNames parent_unknown_names{};
};

// Forgets the value of `name`: conditions on it cannot be decided without cmake.
void make_unknown(Scope& scope, const std::string& name);

// Gives `name` the normal value `value`, which is known from now on.
void assign_normal(Scope& scope, const std::string& name, std::string value);

// Removes the normal value of `name`, which shows its cache value again, if any.
void unset_normal(Scope& scope, const std::string& name);

// Gives `name` the normal value `value`, or an unknown normal value when nullopt.
void assign_normal_or_unknown(Scope& scope, const std::string& name, std::optional<std::string> value);

// Gives the parent directory the value `value` of `name` (unknown when nullopt), as PARENT_SCOPE does.
void assign_parent(Scope& scope, const std::string& name, std::optional<std::string> value);

// Unsets `name` in the parent directory, as PARENT_SCOPE does.
void unset_parent(Scope& scope, const std::string& name);

// The CMake list of `items`: joined with `;`.
std::string join_list(std::span<const std::string> items);

// The arguments of a call as CMake sees them, each marked unknown when it references a variable of
// unknown value; an unknown argument is kept as written, as one item.
struct Values {
    std::vector<std::string> items{};
    std::vector<bool> unknown{};

    // The list of the items [from, to), or nothing when one of them is unknown.
    [[nodiscard]] std::optional<std::string> known_join(std::size_t from, std::size_t to) const;
    // The list of the items [from, to), the unknown ones as written.
    [[nodiscard]] std::string written_join(std::size_t from, std::size_t to) const;
};

// Whether the value of `name` cannot be known in `scope` without cmake: neither in scope nor known
// undefined (`set_names` holds the names set in a scope and never beyond it).
bool is_unknown(const std::string& name, const Scope& scope, const cmake::VariableNames& set_names);

// The arguments `arguments` expanded in `scope`, as `cmake::expand_arguments`, with their unknowns.
Values expand_values(const std::vector<cmake::Argument>& arguments, const Scope& scope,
                     const cmake::VariableNames& set_names);

// The arguments `arguments` expanded in `scope` as `expand_values` does, each as written when it is
// unknown or when it takes a value from the source folder placeholder (SourceRootPlaceholder).
std::vector<std::string> expand_as_written(std::span<const cmake::Argument> arguments, const Scope& scope,
                                           const cmake::VariableNames& set_names);

}  // namespace agentic_cmake::loader
