#include "cmake/block_condition.h"

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "cmake/command_parser.h"

namespace agentic_cmake::cmake {

namespace {

constexpr std::array<std::pair<Compiler, std::string_view>, 5> CompilerIds{{
    {Compiler::Msvc, "MSVC"},
    {Compiler::Gnu, "GNU"},
    {Compiler::Clang, "Clang"},
    {Compiler::AppleClang, "AppleClang"},
    {Compiler::IntelLlvm, "IntelLLVM"},
}};

constexpr std::array<std::pair<Platform, std::string_view>, 3> PlatformNames{{
    {Platform::Windows, "WIN32"},
    {Platform::Apple, "APPLE"},
    {Platform::Linux, "LINUX"},
}};

constexpr std::array<std::pair<Configuration, std::string_view>, 4> ConfigurationNames{{
    {Configuration::Debug, "Debug"},
    {Configuration::Release, "Release"},
    {Configuration::RelWithDebInfo, "RelWithDebInfo"},
    {Configuration::MinSizeRel, "MinSizeRel"},
}};

constexpr std::string_view CompilerIdVariable = "CMAKE_CXX_COMPILER_ID";

template <typename Enum, std::size_t Size>
std::string_view name_of(const std::array<std::pair<Enum, std::string_view>, Size>& names,
                         Enum value) {
    for (const auto& [entry, name] : names) {
        if (entry == value) return name;
    }
    return {};
}

template <typename Enum, std::size_t Size>
std::optional<Enum> value_of(const std::array<std::pair<Enum, std::string_view>, Size>& names,
                             std::string_view name) {
    for (const auto& [entry, entry_name] : names) {
        if (entry_name == name) return entry;
    }
    return std::nullopt;
}

std::string compiler_text(Compiler compiler) {
    if (compiler == Compiler::Msvc) return "MSVC";
    return std::string{CompilerIdVariable} + " STREQUAL \"" +
           std::string{name_of(CompilerIds, compiler)} + "\"";
}

std::string platform_text(Platform platform) { return std::string{name_of(PlatformNames, platform)}; }

// `alternatives` joined by ` OR `, in parentheses when there are several.
template <typename Enum, typename Write>
std::string alternatives_text(const std::set<Enum>& alternatives, bool negated, Write write) {
    std::string text;
    for (const Enum alternative : alternatives) {
        text += (text.empty() ? "" : " OR ") + write(alternative);
    }
    if (alternatives.size() > 1) text = "(" + text + ")";
    return negated ? "NOT " + text : text;
}

// The terms of `condition`, each as written, in the order option, compiler, platform.
std::vector<std::string> term_texts(const BlockCondition& condition) {
    std::vector<std::string> texts;
    if (condition.option) {
        texts.push_back((condition.option->negated ? "NOT " : "") + condition.option->name);
    }
    if (condition.compiler) {
        texts.push_back(alternatives_text(condition.compiler->compilers,
                                          condition.compiler->negated, compiler_text));
    }
    if (condition.platform) {
        texts.push_back(alternatives_text(condition.platform->platforms,
                                          condition.platform->negated, platform_text));
    }
    return texts;
}

std::string joined(const std::vector<std::string>& texts, std::string_view separator) {
    std::string text;
    for (const auto& item : texts) {
        if (!text.empty()) text += separator;
        text += item;
    }
    return text;
}

// The text of `NOT (condition)`, with `NOT` added or removed on a single term.
std::string negated_text(const BlockCondition& condition) {
    const auto texts = term_texts(condition);
    if (texts.size() != 1) return "NOT (" + joined(texts, " AND ") + ")";
    if (texts.front().starts_with("NOT ")) return texts.front().substr(4);
    return "NOT " + texts.front();
}

std::string configurations_text(const std::set<Configuration>& configurations) {
    std::vector<std::string> names;
    for (const Configuration configuration : configurations) {
        names.emplace_back(name_of(ConfigurationNames, configuration));
    }
    return "$<CONFIG:" + joined(names, ",") + ">";
}

std::string configuration_term_text(const ConfigurationTerm& term) {
    const auto text = configurations_text(term.configurations);
    return term.negated ? "$<NOT:" + text + ">" : text;
}

// One alternative of a term: an option name, a compiler or a platform.
using Alternative = std::variant<std::string, Compiler, Platform>;

// A term read from `if()` arguments, before it is put in a condition.
struct ReadTerm {
    std::vector<Alternative> alternatives{};
    bool negated = false;
};

// Reads the arguments of an `if()` written by `block_condition_text`, one token at a time.
class ConditionReader {
public:
    ConditionReader(const std::vector<Argument>& arguments, const OptionNames& declared_options)
        : arguments_{arguments}, declared_options_{declared_options} {}

    std::optional<std::vector<ReadTerm>> terms() {
        std::vector<ReadTerm> terms;
        do {
            auto term = read_term();
            if (!term) return std::nullopt;
            terms.push_back(std::move(*term));
        } while (take_keyword("AND"));
        if (position_ != arguments_.size()) return std::nullopt;
        return terms;
    }

private:
    std::optional<ReadTerm> read_term() {
        ReadTerm term{.negated = take_keyword("NOT")};
        if (!take_keyword("(")) {
            auto alternative = read_alternative(true);
            if (!alternative) return std::nullopt;
            term.alternatives.push_back(std::move(*alternative));
            return term;
        }
        do {
            auto alternative = read_alternative(false);
            if (!alternative) return std::nullopt;
            term.alternatives.push_back(std::move(*alternative));
        } while (take_keyword("OR"));
        if (!take_keyword(")") || term.alternatives.size() < 2) return std::nullopt;
        return term;
    }

    std::optional<Alternative> read_alternative(bool option_allowed) {
        if (take_keyword("MSVC")) return Compiler::Msvc;
        if (take_keyword(CompilerIdVariable)) {
            if (!take_keyword("STREQUAL") || position_ == arguments_.size()) return std::nullopt;
            const auto& id = arguments_[position_++];
            const auto compiler = value_of(CompilerIds, id.value);
            if (id.kind == ArgumentKind::Bracket || !compiler || *compiler == Compiler::Msvc) {
                return std::nullopt;
            }
            return *compiler;
        }
        if (const auto platform = next_unquoted().and_then(
                [](std::string_view name) { return value_of(PlatformNames, name); })) {
            ++position_;
            return *platform;
        }
        const auto name = next_unquoted();
        if (!option_allowed || !name || !declared_options_.contains(*name)) return std::nullopt;
        ++position_;
        return std::string{*name};
    }

    std::optional<std::string_view> next_unquoted() const {
        if (position_ == arguments_.size()) return std::nullopt;
        const auto& argument = arguments_[position_];
        if (argument.kind != ArgumentKind::Unquoted) return std::nullopt;
        return std::string_view{argument.value};
    }

    bool take_keyword(std::string_view keyword) {
        if (next_unquoted() != keyword) return false;
        ++position_;
        return true;
    }

    const std::vector<Argument>& arguments_;
    const OptionNames& declared_options_;
    std::size_t position_ = 0;
};

// Puts `term` in `condition`; false when its alternatives are of different kinds or repeated, or
// when `condition` already has a term of this kind.
bool add_term(BlockCondition& condition, const ReadTerm& term) {
    const auto& first = term.alternatives.front();
    if (const auto* name = std::get_if<std::string>(&first)) {
        if (condition.option) return false;
        condition.option = OptionTerm{.name = *name, .negated = term.negated};
        return true;
    }
    if (std::holds_alternative<Compiler>(first)) {
        if (condition.compiler) return false;
        condition.compiler = CompilerTerm{.negated = term.negated};
    } else {
        if (condition.platform) return false;
        condition.platform = PlatformTerm{.negated = term.negated};
    }
    for (const auto& alternative : term.alternatives) {
        if (alternative.index() != first.index()) return false;
        const bool inserted =
            std::holds_alternative<Compiler>(alternative)
                ? condition.compiler->compilers.insert(std::get<Compiler>(alternative)).second
                : condition.platform->platforms.insert(std::get<Platform>(alternative)).second;
        if (!inserted) return false;
    }
    return true;
}

// The position just after the `>` that closes the `$<` at `start`, or npos.
std::size_t generator_expression_end(std::string_view text, std::size_t start) {
    int depth = 0;
    for (std::size_t index = start; index < text.size(); ++index) {
        if (text.substr(index).starts_with("$<")) {
            ++depth;
            ++index;
        } else if (text[index] == '>' && --depth == 0) {
            return index + 1;
        }
    }
    return std::string_view::npos;
}

// The configurations of the list `Debug,Release`, none when one is unknown or repeated.
std::optional<std::set<Configuration>> read_configurations(std::string_view list) {
    std::set<Configuration> configurations;
    while (true) {
        const auto comma = list.find(',');
        const auto configuration = value_of(ConfigurationNames, list.substr(0, comma));
        if (!configuration || !configurations.insert(*configuration).second) return std::nullopt;
        if (comma == std::string_view::npos) return configurations;
        list.remove_prefix(comma + 1);
    }
}

// The configuration term of `$<CONFIG:…>` or `$<NOT:$<CONFIG:…>>`, the whole of `text`.
std::optional<ConfigurationTerm> read_configuration_term(std::string_view text) {
    const bool negated = text.starts_with("$<NOT:") && text.ends_with(">");
    if (negated) text = text.substr(6, text.size() - 7);
    if (!text.starts_with("$<CONFIG:") || !text.ends_with(">")) return std::nullopt;
    const auto list = text.substr(9, text.size() - 10);
    if (list.find_first_of("$<>") != std::string_view::npos) return std::nullopt;
    return read_configurations(list).transform([negated](auto configurations) {
        return ConfigurationTerm{.configurations = std::move(configurations), .negated = negated};
    });
}

}  // namespace

std::string block_condition_text(const BlockCondition& condition) {
    return joined(term_texts(condition), " AND ");
}

std::string configured_value_text(const ConfiguredValue& value) {
    if (!value.configuration) return value.value;
    return "$<" + configuration_term_text(*value.configuration) + ":" + value.value + ">";
}

std::string condition_column_text(const ChainConditions& chain, std::optional<std::size_t> branch,
                                  const std::optional<ConfigurationTerm>& configuration) {
    std::vector<std::string> texts;
    if (branch) {
        for (std::size_t index = 0; index < *branch; ++index) {
            if (chain.at(index)) texts.push_back(negated_text(*chain.at(index)));
        }
        if (chain.at(*branch)) texts.push_back(block_condition_text(*chain.at(*branch)));
    }
    if (configuration) texts.push_back(configuration_term_text(*configuration));
    return joined(texts, " AND ");
}

std::optional<BlockCondition> parse_block_condition(const std::vector<Argument>& arguments,
                                                    const OptionNames& declared_options) {
    const auto terms = ConditionReader{arguments, declared_options}.terms();
    if (!terms) return std::nullopt;
    BlockCondition condition;
    for (const auto& term : *terms) {
        if (!add_term(condition, term)) return std::nullopt;
    }
    return condition;
}

ConfiguredValue read_configured_value(std::string_view text) {
    const ConfiguredValue plain{.value = std::string{text}};
    if (!text.starts_with("$<$<") || generator_expression_end(text, 0) != text.size()) return plain;
    const auto term_end = generator_expression_end(text, 2);
    if (term_end == std::string_view::npos || text.substr(term_end, 1) != ":") return plain;
    const auto term = read_configuration_term(text.substr(2, term_end - 2));
    if (!term) return plain;
    return {.value = std::string{text.substr(term_end + 1, text.size() - term_end - 2)},
            .configuration = term};
}

}  // namespace agentic_cmake::cmake
