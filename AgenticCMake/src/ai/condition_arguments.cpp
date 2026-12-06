#include "ai/condition_arguments.h"

#include <nlohmann/json.hpp>

#include <set>
#include <string>
#include <vector>

#include "cmake/block_condition.h"

namespace agentic_cmake::ai {

namespace {

using nlohmann::json;

std::string not_an_object(std::string_view name) { return "Argument " + std::string{name} + " must be an object"; }

// The values of the array of strings `name` of `term`, each refused like enum_argument when it is unknown.
template <class Enum>
Argument<std::set<Enum>> enum_set_argument(const json& term, std::string_view name) {
    return strings_argument(term, name).and_then([&](const std::vector<std::string>& texts) -> Argument<std::set<Enum>> {
        std::set<Enum> values;
        for (const auto& text : texts) {
            const auto value = enum_argument<Enum>(json{{std::string{name}, text}}, name);
            if (!value) {
                return std::unexpected(value.error());
            }
            values.insert(*value);
        }
        return values;
    });
}

// A term made of a set of enumerators `values` read from the array `name`, and of `negated`.
template <class Term, class Enum>
Argument<Term> read_set_term(const json& term, std::string_view name, std::set<Enum> Term::* values) {
    return enum_set_argument<Enum>(term, name).and_then([&](std::set<Enum> read) -> Argument<Term> {
        return optional_boolean_argument(term, "negated").transform([&](std::optional<bool> negated) {
            Term result{};
            result.*values = std::move(read);
            result.negated = negated.value_or(false);
            return result;
        });
    });
}

Argument<cmake::OptionTerm> read_option_term(const json& term) {
    return string_argument(term, "name").and_then([&](std::string name) {
        return optional_boolean_argument(term, "negated").transform([&](std::optional<bool> negated) {
            return cmake::OptionTerm{.name = std::move(name), .negated = negated.value_or(false)};
        });
    });
}

Argument<cmake::CompilerTerm> read_compiler_term(const json& term) {
    return read_set_term(term, "compilers", &cmake::CompilerTerm::compilers);
}

Argument<cmake::PlatformTerm> read_platform_term(const json& term) {
    return read_set_term(term, "platforms", &cmake::PlatformTerm::platforms);
}

// The object `name` of `arguments` read by `read`: nullopt when it is absent, refused when it is not an object.
template <class Read>
auto optional_object_argument(const json& arguments, std::string_view name, Read read)
    -> Argument<std::optional<typename std::invoke_result_t<Read, const json&>::value_type>> {
    const auto found = arguments.find(std::string{name});
    if (found == arguments.end()) {
        return std::nullopt;
    }
    if (!found->is_object()) {
        return std::unexpected(not_an_object(name));
    }
    return read(*found);
}

template <class Enum>
json enum_set_json(const std::set<Enum>& values) {
    auto texts = json::array();
    for (const auto value : values) {
        texts.push_back(enum_text(value));
    }
    return texts;
}

template <class Enum>
json set_term_schema(std::string_view name) {
    return json{{"type", "object"},
                {"properties",
                 {{std::string{name}, {{"type", "array"}, {"items", enum_schema<Enum>()}}},
                  {"negated", {{"type", "boolean"}}}}},
                {"required", {std::string{name}}}};
}

}  // namespace

Argument<cmake::BlockCondition> read_block_condition(const json& condition) {
    if (!condition.is_object()) {
        return std::unexpected(not_an_object("condition"));
    }
    auto option = optional_object_argument(condition, "option", read_option_term);
    auto compiler = optional_object_argument(condition, "compiler", read_compiler_term);
    auto platform = optional_object_argument(condition, "platform", read_platform_term);
    if (!option) {
        return std::unexpected(option.error());
    }
    if (!compiler) {
        return std::unexpected(compiler.error());
    }
    if (!platform) {
        return std::unexpected(platform.error());
    }
    return cmake::BlockCondition{.option = *option, .compiler = *compiler, .platform = *platform};
}

Argument<cmake::ConfigurationTerm> read_configuration_term(const json& term) {
    if (!term.is_object()) {
        return std::unexpected(not_an_object("configuration"));
    }
    return read_set_term(term, "configurations", &cmake::ConfigurationTerm::configurations);
}

Argument<std::optional<cmake::BlockCondition>> optional_condition_argument(const json& arguments,
                                                                           std::string_view name) {
    return optional_object_argument(arguments, name, read_block_condition);
}

Argument<std::optional<cmake::ConfigurationTerm>> optional_configuration_argument(const json& arguments,
                                                                                  std::string_view name) {
    return optional_object_argument(arguments, name, read_configuration_term);
}

json block_condition_json(const cmake::BlockCondition& condition) {
    auto written = json::object();
    if (condition.option) {
        written["option"] = {{"name", condition.option->name}, {"negated", condition.option->negated}};
    }
    if (condition.compiler) {
        written["compiler"] = {{"compilers", enum_set_json(condition.compiler->compilers)},
                               {"negated", condition.compiler->negated}};
    }
    if (condition.platform) {
        written["platform"] = {{"platforms", enum_set_json(condition.platform->platforms)},
                               {"negated", condition.platform->negated}};
    }
    return written;
}

json configuration_term_json(const cmake::ConfigurationTerm& term) {
    return {{"configurations", enum_set_json(term.configurations)}, {"negated", term.negated}};
}

json block_condition_schema() {
    const json option{{"type", "object"},
                      {"properties", {{"name", {{"type", "string"}}}, {"negated", {{"type", "boolean"}}}}},
                      {"required", {"name"}}};
    return json{{"type", "object"},
                {"properties",
                 {{"option", option},
                  {"compiler", set_term_schema<cmake::Compiler>("compilers")},
                  {"platform", set_term_schema<cmake::Platform>("platforms")}}}};
}

json configuration_term_schema() { return set_term_schema<cmake::Configuration>("configurations"); }

}  // namespace agentic_cmake::ai
