#include "cmake/condition.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <locale>
#include <optional>
#include <ranges>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>

namespace agentic_cmake::cmake {

namespace {

// One argument of the condition after the expansion of its variable references.
struct Token {
    std::string text;
    bool quoted = false;         // quoted or bracket: never a keyword nor a variable name
    bool unknown_value = false;   // it references a variable that the files never set
};

constexpr std::array UnsupportedUnary{"EXISTS",        "COMMAND",     "POLICY",
                                      "TARGET",        "TEST",        "IS_DIRECTORY",
                                      "IS_SYMLINK",    "IS_ABSOLUTE", "IS_READABLE",
                                      "IS_WRITABLE",   "IS_EXECUTABLE"};
constexpr std::array SupportedBinary{"STREQUAL",      "EQUAL",           "LESS",
                                     "GREATER",       "LESS_EQUAL",      "GREATER_EQUAL",
                                     "VERSION_LESS",  "VERSION_GREATER", "VERSION_EQUAL"};
constexpr std::array UnsupportedBinary{"MATCHES",       "STRLESS",
                                       "STRGREATER",    "STRLESS_EQUAL",
                                       "STRGREATER_EQUAL", "VERSION_LESS_EQUAL",
                                       "VERSION_GREATER_EQUAL", "IN_LIST",
                                       "IS_NEWER_THAN", "PATH_EQUAL"};
constexpr std::array LogicKeywords{"(", ")", "NOT", "AND", "OR", "DEFINED"};

bool contains(const auto& words, std::string_view word) {
    return std::ranges::find(words, word) != words.end();
}

std::string upper(std::string_view text) {
    std::string result(text);
    std::ranges::transform(result, result.begin(), [](unsigned char c) { return std::toupper(c); });
    return result;
}

// The variables in scope and the names that the project sets: a set name out of scope is undefined.
struct Known {
    const Variables& variables;
    const VariableNames& set_names;

    [[nodiscard]] bool knows(std::string_view name) const {
        return variables.contains(name) || set_names.contains(name);
    }
};

bool references_unknown_variable(std::string text, const Known& known) {
    for (int guard = 0; guard < 100; ++guard) {  // innermost reference first
        const auto start = text.rfind("${");
        const auto end = start == std::string::npos ? start : text.find('}', start);
        if (end == std::string::npos) return false;
        const auto name = std::string_view(text).substr(start + 2, end - start - 2);
        if (!known.knows(name)) return true;
        const auto found = known.variables.find(name);
        text.replace(start, end + 1 - start, found == known.variables.end() ? "" : found->second);
    }
    return false;
}

std::vector<Token> tokens_of(const std::vector<Argument>& arguments, const Known& known) {
    std::vector<Token> tokens;
    for (const auto& argument : arguments) {
        if (argument.kind == ArgumentKind::Bracket) {
            tokens.push_back({argument.value, true, false});
            continue;
        }
        const bool unknown = references_unknown_variable(argument.value, known);
        const auto expanded = expand_variables(argument.value, known.variables);
        if (argument.kind == ArgumentKind::Quoted) {
            tokens.push_back({expanded, true, unknown});
            continue;
        }
        const auto before = tokens.size();
        for (const auto item : std::views::split(expanded, ';')) {
            if (!item.empty()) tokens.push_back({std::string(std::string_view(item)), false, unknown});
        }
        // CMake drops an unquoted argument that expands to nothing; one whose value is unknown stays.
        if (tokens.size() == before && unknown) tokens.push_back({"", true, true});
    }
    return tokens;
}

std::optional<double> number_of(const std::string& text) {
    if (text.empty()) return std::nullopt;
    // The classic locale: a decimal point whatever the locale of the app (`0,5` under fr_FR with strtod).
    std::istringstream stream{text};
    stream.imbue(std::locale::classic());
    double number = 0;
    stream >> std::noskipws >> number;
    return stream && stream.peek() == std::istringstream::traits_type::eof() ? std::optional{number}
                                                                            : std::nullopt;
}

bool is_off(std::string_view value) {
    const auto text = upper(value);
    return text.empty() || text.ends_with("-NOTFOUND") ||
           contains(std::array{"0", "OFF", "NO", "FALSE", "N", "IGNORE", "NOTFOUND"}, text);
}

std::optional<bool> constant_value(const std::string& text) {
    if (contains(std::array{"1", "ON", "YES", "TRUE", "Y"}, upper(text))) return true;
    if (is_off(text)) return false;
    if (const auto number = number_of(text)) return *number != 0;
    return std::nullopt;
}

bool looks_like_variable(std::string_view text) {
    const bool identifier = !text.empty() && !std::isdigit(static_cast<unsigned char>(text[0])) &&
                            std::ranges::all_of(text, [](unsigned char c) {
                                return std::isalnum(c) || c == '_';
                            });
    const bool upper_case = std::ranges::none_of(text, [](unsigned char c) {
        return std::islower(c);
    });
    return identifier && (upper_case || text.contains('_'));
}

int compare_versions(std::string_view left, std::string_view right) {
    while (!left.empty() || !right.empty()) {
        const auto take = [](std::string_view& version) {
            const auto dot = version.find('.');
            const auto part = std::string(version.substr(0, dot));
            version = dot == std::string_view::npos ? std::string_view{} : version.substr(dot + 1);
            return std::strtoul(part.c_str(), nullptr, 10);
        };
        const auto left_part = take(left);
        const auto right_part = take(right);
        if (left_part != right_part) return left_part < right_part ? -1 : 1;
    }
    return 0;
}

bool compare(const std::string& op, const std::string& left, const std::string& right) {
    if (op == "STREQUAL") return left == right;
    if (op.starts_with("VERSION_")) {
        const int order = compare_versions(left, right);
        return op == "VERSION_LESS" ? order < 0 : op == "VERSION_GREATER" ? order > 0 : order == 0;
    }
    const auto left_number = number_of(left);
    const auto right_number = number_of(right);
    if (!left_number || !right_number) return false;
    const auto order = *left_number <=> *right_number;
    if (op == "EQUAL") return order == 0;
    if (op == "LESS") return order < 0;
    if (op == "GREATER") return order > 0;
    if (op == "LESS_EQUAL") return order <= 0;
    return order >= 0;
}

Condition condition_of(bool value) { return value ? Condition::True : Condition::False; }

Condition negate(Condition value) {
    if (value == Condition::Undecided) return value;
    return value == Condition::True ? Condition::False : Condition::True;
}

// `AND` when `absorbing` is False, `OR` when it is True.
Condition combine(Condition left, Condition right, Condition absorbing) {
    if (left == absorbing || right == absorbing) return absorbing;
    if (left == Condition::Undecided || right == Condition::Undecided) return Condition::Undecided;
    return left;
}

// A recursive descent over the tokens: AND and OR with the same precedence, read left to
// right as CMake does, then NOT, then the comparisons.
class Evaluator {
public:
    Evaluator(std::vector<Token> tokens, const Known& known)
        : tokens_(std::move(tokens)), known_(known) {}

    Condition evaluate() {
        if (tokens_.empty()) return Condition::False;
        if (tokens_.size() == 1) return truth(tokens_.front());  // even a keyword is a variable name
        const auto result = logic();
        return malformed_ || position_ != tokens_.size() ? Condition::Undecided : result;
    }

private:
    // `negation ((AND | OR) negation)*`, read left to right.
    Condition logic() {
        auto result = negation();
        while (at_keyword("AND") || at_keyword("OR")) {
            const auto absorbing = at_keyword("AND") ? Condition::False : Condition::True;
            ++position_;
            result = combine(result, negation(), absorbing);
        }
        return result;
    }

    Condition negation() {
        if (!at_keyword("NOT")) return primary();
        ++position_;
        if (at_keyword("NOT")) malformed_ = true;  // CMake rejects `NOT NOT x`, not `NOT (NOT x)`
        return negate(primary());
    }

    Condition primary() {
        if (at_keyword("(")) {
            ++position_;
            const auto result = logic();
            if (!at_keyword(")")) malformed_ = true;
            ++position_;
            return result;
        }
        if (at_keyword("DEFINED")) {
            ++position_;
            const auto name = operand();
            if (!name || name->quoted || !known_.knows(name->text)) return Condition::Undecided;
            return condition_of(known_.variables.contains(name->text));
        }
        if (at_any(UnsupportedUnary)) {
            ++position_;
            operand();
            return Condition::Undecided;
        }
        return comparison();
    }

    Condition comparison() {
        const auto left = operand();
        if (!left) return Condition::Undecided;
        if (at_any(UnsupportedBinary)) {
            ++position_;
            operand();
            return Condition::Undecided;
        }
        if (!at_any(SupportedBinary)) return truth(*left);
        const auto op = tokens_[position_++].text;
        const auto right = operand();
        const auto left_value = value_of(*left);
        const auto right_value = right ? value_of(*right) : std::nullopt;
        if (!left_value || !right_value) return Condition::Undecided;
        return condition_of(compare(op, *left_value, *right_value));
    }

    // The next token, when it is no keyword; otherwise the condition is malformed.
    std::optional<Token> operand() {
        const bool keyword = position_ < tokens_.size() && !tokens_[position_].quoted &&
                             (contains(LogicKeywords, tokens_[position_].text) ||
                              at_any(SupportedBinary) || at_any(UnsupportedBinary));
        if (position_ >= tokens_.size() || keyword) {
            malformed_ = true;
            return std::nullopt;
        }
        return tokens_[position_++];
    }

    // The value of a comparison operand, dereferenced when it names a known variable.
    std::optional<std::string> value_of(const Token& token) const {
        if (token.unknown_value) return std::nullopt;
        if (token.quoted) return token.text;
        if (const auto found = known_.variables.find(token.text); found != known_.variables.end()) {
            return found->second;
        }
        if (looks_like_variable(token.text) && !constant_value(token.text) &&
            !known_.set_names.contains(token.text)) {
            return std::nullopt;
        }
        return token.text;
    }

    Condition truth(const Token& token) const {
        if (token.unknown_value) return Condition::Undecided;
        if (const auto constant = constant_value(token.text)) return condition_of(*constant);
        if (token.quoted) return Condition::False;
        if (!known_.knows(token.text)) return Condition::Undecided;
        const auto found = known_.variables.find(token.text);
        return condition_of(found != known_.variables.end() && !is_off(found->second));
    }

    bool at_keyword(std::string_view keyword) const {
        return position_ < tokens_.size() && !tokens_[position_].quoted &&
               tokens_[position_].text == keyword;
    }

    bool at_any(const auto& keywords) const {
        return std::ranges::any_of(keywords, [&](std::string_view word) { return at_keyword(word); });
    }

    std::vector<Token> tokens_;
    Known known_;
    std::size_t position_ = 0;
    bool malformed_ = false;
};

}  // namespace

Condition evaluate_condition(const std::vector<Argument>& arguments, const Variables& variables,
                             const VariableNames& set_names) {
    const Known known{variables, set_names};
    return Evaluator(tokens_of(arguments, known), known).evaluate();
}

}  // namespace agentic_cmake::cmake
