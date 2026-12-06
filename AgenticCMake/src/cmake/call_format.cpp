#include "cmake/call_format.h"

#include <array>
#include <cstddef>
#include <span>

namespace agentic_cmake::cmake {

namespace {

// A visibility keyword (empty for the values with no visibility) and its values.
struct KeywordValues {
    std::string_view keyword;
    std::span<const std::string> values;
};

// The values of each visibility, in the written order of the keywords.
std::array<KeywordValues, 4> keyword_values(const CallValues& values) {
    return {{{"", values.no_visibility},
             {"PUBLIC", values.public_values},
             {"PRIVATE", values.private_values},
             {"INTERFACE", values.interface_values}}};
}

// The characters that an unquoted CMake argument cannot hold as they are: whitespace, list
// separator, quote, parentheses, comment start and escape.
constexpr std::string_view CharactersToQuote = " \t\n\r\v\f;\"()#\\";

// The value as a CMake argument: quoted, with `\"` and `\\` escapes, when it holds a character
// that an unquoted argument cannot hold.
std::string argument(std::string_view value) {
    if (value.find_first_of(CharactersToQuote) == std::string_view::npos) {
        return std::string(value);
    }
    std::string quoted = "\"";
    for (const char c : value) {
        if (c == '"' || c == '\\') {
            quoted += '\\';
        }
        quoted += c;
    }
    return quoted + '"';
}

std::size_t value_count(const CallValues& values) {
    std::size_t count = 0;
    for (const auto& [keyword, list] : keyword_values(values)) {
        count += list.size();
    }
    return count;
}

// The arguments after the target, all on the line of the command.
std::string one_line_arguments(const CallValues& values) {
    std::string text;
    for (const auto& [keyword, list] : keyword_values(values)) {
        for (const auto& value : list) {
            text += keyword.empty() ? "" : " " + std::string(keyword);
            text += " " + argument(value);
        }
    }
    return text;
}

// The arguments after the target, one keyword or value per indented line.
std::string multi_line_arguments(const CallValues& values) {
    std::string text;
    for (const auto& [keyword, list] : keyword_values(values)) {
        if (list.empty()) {
            continue;
        }
        const std::string_view value_indent = keyword.empty() ? "    " : "        ";
        if (!keyword.empty()) {
            text += "\n    " + std::string(keyword);
        }
        for (const auto& value : list) {
            text += "\n" + std::string(value_indent) + argument(value);
        }
    }
    return text + "\n";
}

}  // namespace

std::string target_call(std::string_view command, std::string_view target, const CallValues& values) {
    const auto count = value_count(values);
    if (count == 0) {
        return {};
    }
    const auto arguments = count == 1 ? one_line_arguments(values) : multi_line_arguments(values);
    return std::string(command) + "(" + std::string(target) + arguments + ")";
}

std::string add_call(AddCallType type, std::string_view target, bool type_keyword) {
    const auto library = [target, type_keyword](std::string_view kind) {
        return "add_library(" + std::string(target) + (type_keyword ? " " + std::string(kind) : "") + ")";
    };
    switch (type) {
    case AddCallType::Executable:
        return "add_executable(" + std::string(target) + ")";
    case AddCallType::StaticLibrary:
        return library("STATIC");
    case AddCallType::SharedLibrary:
        return library("SHARED");
    case AddCallType::ModuleLibrary:
        return library("MODULE");
    case AddCallType::ObjectLibrary:
        return library("OBJECT");
    case AddCallType::InterfaceLibrary:
        return library("INTERFACE");
    }
    return {};
}

}  // namespace agentic_cmake::cmake
