#include "cmake/command_parser.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <optional>

namespace agentic_cmake::cmake {

namespace {

bool is_space(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

bool is_identifier_char(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_';
}

bool ends_unquoted(char c) {
    return is_space(c) || c == '(' || c == ')' || c == '#' || c == '"';
}

// Whether `argument` is the nested parenthesis `parenthesis`, not a quoted or bracket one.
bool is_parenthesis(const Argument& argument, std::string_view parenthesis) {
    return argument.kind == ArgumentKind::Unquoted && argument.value == parenthesis;
}

std::string lower_case(std::string_view text) {
    auto result = std::string{text};
    for (auto& c : result) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return result;
}

// The character that `\c` stands for, or nothing when the escape is kept as written (`\;`).
std::optional<char> escaped(char c) {
    switch (c) {
        case 'n': return '\n';
        case 't': return '\t';
        case 'r': return '\r';
        case ';': return std::nullopt;
        default: return c;
    }
}

// Reads a CMake file from left to right, counting lines.
class Reader {
public:
    explicit Reader(std::string_view text) : text_(text) {}

    std::vector<CommandCall> calls() {
        auto result = std::vector<CommandCall>{};
        while (!at_end()) {
            if (peek() == '#') {
                skip_comment();
            } else if (is_identifier_char(peek())) {
                if (auto call = command_call()) {
                    result.push_back(std::move(*call));
                }
            } else {
                advance();
            }
        }
        return result;
    }

private:
    bool at_end() const { return pos_ >= text_.size(); }
    char peek(std::size_t ahead = 0) const {
        return pos_ + ahead < text_.size() ? text_[pos_ + ahead] : '\0';
    }
    char advance() {
        const char c = text_[pos_++];
        line_ += c == '\n' ? 1 : 0;
        return c;
    }

    // The length of the `[==[` at the current position, or 0 when there is none.
    std::size_t bracket_open_length() const {
        if (peek() != '[') {
            return 0;
        }
        std::size_t length = 1;
        while (peek(length) == '=') {
            ++length;
        }
        return peek(length) == '[' ? length + 1 : 0;
    }

    // The content of the bracket whose `[==[` of `open_length` is at the current position.
    std::string bracket(std::size_t open_length) {
        const auto close = "]" + std::string(open_length - 2, '=') + "]";
        for (std::size_t i = 0; i < open_length; ++i) {
            advance();
        }
        const auto end = std::min(text_.find(close, pos_), text_.size());
        auto content = std::string{text_.substr(pos_, end - pos_)};
        while (pos_ < end) {
            advance();
        }
        for (std::size_t i = 0; i < close.size() && !at_end(); ++i) {
            advance();
        }
        return content;
    }

    void skip_comment() {
        advance();
        if (const auto open_length = bracket_open_length()) {
            bracket(open_length);
            return;
        }
        while (!at_end() && peek() != '\n') {
            advance();
        }
    }

    void skip_spaces() {
        while (!at_end() && (peek() == ' ' || peek() == '\t')) {
            advance();
        }
    }

    // The escape whose `\` is at the current position, appended to `value`.
    void append_escape(std::string& value) {
        advance();
        if (at_end()) {
            value += '\\';
            return;
        }
        const char c = advance();
        if (const auto character = escaped(c)) {
            value += *character;
        } else {
            value += '\\';
            value += c;
        }
    }

    std::string quoted() {
        advance();
        auto value = std::string{};
        while (!at_end() && peek() != '"') {
            if (peek() == '\\' && peek(1) == '\n') {
                advance();
                advance();
            } else if (peek() == '\\') {
                append_escape(value);
            } else {
                value += advance();
            }
        }
        if (!at_end()) {
            advance();
        }
        return value;
    }

    // The length of the make variable `$(NAME)` at `ahead`, or 0 when there is none.
    std::size_t make_variable_length(std::size_t ahead) const {
        if (peek(ahead) != '$' || peek(ahead + 1) != '(') {
            return 0;
        }
        std::size_t length = 2;
        while (is_identifier_char(peek(ahead + length))) {
            ++length;
        }
        return peek(ahead + length) == ')' ? length + 1 : 0;
    }

    // The length of the quoted part `"..."` of an unquoted argument at the current position, as
    // in `-Da="b c"`, or 0 when it is a quoted argument of its own (it holds a line end, a `(`,
    // a `)` or a `#`, or is not closed). CMake keeps such a part, quotes included, in the
    // unquoted argument.
    std::size_t quoted_part_length() const {
        std::size_t length = 1;
        while (peek(length) != '"') {
            const char c = peek(length);
            if (c == '\\' && peek(length + 1) != '\n' && peek(length + 1) != '\0') {
                length += 2;
            } else if (const auto make_variable = make_variable_length(length)) {
                length += make_variable;
            } else if (c == '\0' || c == '\n' || c == '\r' || c == '(' || c == ')' || c == '#') {
                return 0;
            } else {
                ++length;
            }
        }
        return length + 1;
    }

    std::string unquoted() {
        auto value = std::string{};
        std::size_t quoted_part_end = 0;  // where the quoted part being read ends
        while (!at_end()) {
            if (pos_ >= quoted_part_end && peek() == '"') {
                const auto length = quoted_part_length();
                if (length == 0) {
                    break;
                }
                quoted_part_end = pos_ + length;
                value += advance();
            } else if (pos_ >= quoted_part_end && ends_unquoted(peek())) {
                break;
            } else if (peek() == '\\') {
                append_escape(value);
            } else {
                value += advance();
            }
        }
        return value;
    }

    // The next argument, or nothing for a comment or a space.
    std::optional<Argument> argument() {
        const char c = peek();
        if (c == '#') {
            skip_comment();
            return std::nullopt;
        }
        if (is_space(c)) {
            advance();
            return std::nullopt;
        }
        if (c == '"') {
            return Argument{quoted(), ArgumentKind::Quoted};
        }
        if (const auto open_length = bracket_open_length()) {
            return Argument{bracket(open_length), ArgumentKind::Bracket};
        }
        if (c == '(' || c == ')') {
            return Argument{std::string(1, advance()), ArgumentKind::Unquoted};
        }
        return Argument{unquoted(), ArgumentKind::Unquoted};
    }

    // The call whose name starts at the current position, or nothing when no `(` follows it.
    std::optional<CommandCall> command_call() {
        auto call = CommandCall{.name = {}, .arguments = {}, .line = line_};
        const auto start = pos_;
        while (!at_end() && is_identifier_char(peek())) {
            advance();
        }
        call.name = lower_case(text_.substr(start, pos_ - start));
        skip_spaces();
        if (peek() != '(') {
            return std::nullopt;
        }
        advance();
        int depth = 1;
        while (!at_end()) {
            auto next = argument();
            if (!next) {
                continue;
            }
            depth += is_parenthesis(*next, "(") ? 1 : 0;
            if (is_parenthesis(*next, ")") && --depth == 0) {
                break;
            }
            call.arguments.push_back(std::move(*next));
        }
        return call;
    }

    std::string_view text_;
    std::size_t pos_ = 0;
    int line_ = 1;
};

// The items of the list `value`: split on each `;` that no `\` escapes, empty items dropped.
std::vector<std::string> list_items(std::string_view value) {
    auto items = std::vector<std::string>{};
    auto item = std::string{};
    for (std::size_t i = 0; i < value.size(); ++i) {
        if (value[i] == ';' && (i == 0 || value[i - 1] != '\\')) {
            if (!item.empty()) {
                items.push_back(std::move(item));
            }
            item.clear();
        } else {
            item += value[i];
        }
    }
    if (!item.empty()) {
        items.push_back(std::move(item));
    }
    return items;
}

}  // namespace

std::vector<CommandCall> parse_commands(std::string_view text) {
    return Reader{text}.calls();
}

std::vector<std::string> expand_arguments(const std::vector<Argument>& arguments,
                                          const Variables& variables) {
    auto result = std::vector<std::string>{};
    for (const auto& argument : arguments) {
        switch (argument.kind) {
            case ArgumentKind::Bracket:
                result.push_back(argument.value);
                break;
            case ArgumentKind::Quoted:
                result.push_back(expand_variables(argument.value, variables));
                break;
            case ArgumentKind::Unquoted:
                for (auto& item : list_items(expand_variables(argument.value, variables))) {
                    result.push_back(std::move(item));
                }
                break;
        }
    }
    return result;
}

}  // namespace agentic_cmake::cmake
