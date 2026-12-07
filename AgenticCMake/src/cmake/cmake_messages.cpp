#include "cmake/cmake_messages.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <utility>

namespace agentic_cmake::cmake {

namespace {

constexpr std::string_view CallStackHeader = "Call Stack (most recent call first):";

struct SeverityPrefix {
    std::string_view prefix;
    CMakeSeverity severity;
};

// A header starts with one of these, then may give a kind in parentheses, as in `CMake Warning (dev)`.
constexpr std::array SeverityPrefixes{
    SeverityPrefix{"CMake Deprecation Warning", CMakeSeverity::Deprecation},
    SeverityPrefix{"CMake Warning", CMakeSeverity::Warning},
    SeverityPrefix{"CMake Error", CMakeSeverity::Error},
};

// The kind that makes a `CMake Warning` a deprecation, as cmake 4.5 prints it.
constexpr std::string_view DeprecatedKind = "deprecated";

std::vector<std::string_view> split_lines(std::string_view output) {
    std::vector<std::string_view> lines;
    while (!output.empty()) {
        const auto end = output.find('\n');
        auto line = output.substr(0, end);
        if (line.ends_with('\r')) {
            line.remove_suffix(1);
        }
        lines.push_back(line);
        output = end == std::string_view::npos ? std::string_view{} : output.substr(end + 1);
    }
    return lines;
}

bool is_blank(std::string_view line) { return line.find_first_not_of(" \t") == std::string_view::npos; }

bool is_indented(std::string_view line) { return line.starts_with(' ') || line.starts_with('\t'); }

// Reads `f:3 (command):` into the file and line of `message`; false when `location` is not of this form.
bool read_location(std::string_view location, CMakeMessage& message) {
    const auto open = location.rfind(" (");
    if (open == std::string_view::npos || !location.ends_with("):")) {
        return false;
    }
    const auto file_and_line = location.substr(0, open);
    const auto colon = file_and_line.rfind(':');
    if (colon == std::string_view::npos) {
        return false;
    }
    const auto digits = file_and_line.substr(colon + 1);
    int line = 0;
    const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), line);
    if (error != std::errc{} || end != digits.data() + digits.size()) {
        return false;
    }
    message.file = std::string(file_and_line.substr(0, colon));
    message.line = line;
    return true;
}

// The message that `line` starts, with its first text when it has no location; nothing for another line.
std::optional<CMakeMessage> read_header(std::string_view line) {
    const auto found = std::ranges::find_if(SeverityPrefixes, [&](const SeverityPrefix& entry) {
        return line.starts_with(entry.prefix);
    });
    if (found == SeverityPrefixes.end()) {
        return std::nullopt;
    }
    CMakeMessage message;
    message.severity = found->severity;
    auto rest = line.substr(found->prefix.size());
    if (const auto close = rest.find(')'); rest.starts_with(" (") && close != std::string_view::npos) {
        if (found->severity == CMakeSeverity::Warning && rest.substr(2, close - 2) == DeprecatedKind) {
            message.severity = CMakeSeverity::Deprecation;
        }
        rest.remove_prefix(close + 1);
    }
    if (rest.starts_with(" at ") && read_location(rest.substr(4), message)) {
        return message;
    }
    if (rest.starts_with(':')) {
        const auto text = rest.substr(1);
        message.text = std::string(text.substr(std::min(text.find_first_not_of(' '), text.size())));
        return message;
    }
    return std::nullopt;
}

// The indented lines from `first`, blank lines inside included, and the index of the line after them.
std::pair<std::vector<std::string_view>, std::size_t> indented_block(const std::vector<std::string_view>& lines,
                                                                     std::size_t first) {
    std::size_t end = first;
    std::size_t last_indented = first;
    while (end < lines.size() && (is_blank(lines[end]) || is_indented(lines[end]))) {
        ++end;
        if (!is_blank(lines[end - 1])) {
            last_indented = end;
        }
    }
    return {{lines.begin() + static_cast<std::ptrdiff_t>(first),
             lines.begin() + static_cast<std::ptrdiff_t>(last_indented)},
            last_indented};
}

std::string dedented(const std::vector<std::string_view>& block) {
    std::size_t indent = std::string_view::npos;
    for (const auto line : block) {
        if (!is_blank(line)) {
            indent = std::min(indent, line.find_first_not_of(" \t"));
        }
    }
    std::string text;
    for (std::size_t index = 0; index < block.size(); ++index) {
        if (index > 0) {
            text += '\n';
        }
        text += is_blank(block[index]) ? std::string_view{} : block[index].substr(indent);
    }
    return text;
}

void append_line(std::string& text, std::string_view line) {
    if (!text.empty()) {
        text += '\n';
    }
    text += line;
}

}  // namespace

std::vector<CMakeMessage> parse_cmake_messages(std::string_view output) {
    const auto lines = split_lines(output);
    std::vector<CMakeMessage> messages;
    std::size_t index = 0;
    while (index < lines.size()) {
        auto message = read_header(lines[index]);
        ++index;
        if (!message) {
            continue;
        }
        auto [block, next] = indented_block(lines, index);
        if (!block.empty()) {
            append_line(message->text, dedented(block));
        }
        index = next;
        while (index < lines.size() && is_blank(lines[index])) {
            ++index;
        }
        if (index < lines.size() && lines[index] == CallStackHeader) {
            append_line(message->text, CallStackHeader);
            auto [stack, after_stack] = indented_block(lines, index + 1);
            for (const auto line : stack) {
                append_line(message->text, line);
            }
            index = after_stack;
        }
        messages.push_back(std::move(*message));
    }
    return messages;
}

std::optional<std::filesystem::path> message_location(const CMakeMessage& message,
                                                      const std::filesystem::path& source) {
    if (!message.file) {
        return std::nullopt;
    }
    const std::filesystem::path file(*message.file);
    return file.is_absolute() ? file : source / file;
}

}  // namespace agentic_cmake::cmake
