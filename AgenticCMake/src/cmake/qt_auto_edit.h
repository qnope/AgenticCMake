#pragma once

#include <string>
#include <string_view>

// The CMake text edits of the AUTOMOC, AUTOUIC and AUTORCC switches. A call is edited only when it is unlocked:
// outside any `if()`, `foreach()`, `while()`, `function()` or `macro()` body, and with no argument that holds
// `${`, `$<` or `@`. An edited call is written again on one line, or with one property per indented line when
// it spanned several lines.
namespace agentic_cmake::cmake {

// `text` where the property `property` of `target` is `value`: changed in place in the unlocked
// `set_target_properties(<target> PROPERTIES ...)` call of `target` alone that holds it; otherwise, once the
// property is removed as by remove_target_property, added at the end of the first unlocked
// `set_target_properties` call of `target` alone, else written as `set_target_properties(<target> PROPERTIES
// <property> <value>)` on its own line after the `add_*` call of `target` and the `target_*(<target> ...)` calls
// that follow it, else appended as by `append_calls`.
std::string set_target_property(std::string_view text, std::string_view target, std::string_view property,
                                std::string_view value);

// `text` without the pair `<property> <value>` in the unlocked `set_target_properties` calls that name `target`
// (also for their other targets), a call left with no property removed, and without `target` in the unlocked
// `set_property(TARGET ... PROPERTY <property> ...)` calls, a call left with no target removed.
std::string remove_target_property(std::string_view text, std::string_view target, std::string_view property);

// `text` with `set(<variable> ON)` on its own line after the last unconditional `project()` call (at the top
// without one).
std::string set_variable_on(std::string_view text, std::string_view variable);

// `text` without the lines of its unconditional `set(<variable> ...)` calls.
std::string remove_variable(std::string_view text, std::string_view variable);

}  // namespace agentic_cmake::cmake
