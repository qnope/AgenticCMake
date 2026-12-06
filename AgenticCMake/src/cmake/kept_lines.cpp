#include "cmake/kept_lines.h"

#include <algorithm>
#include <cstddef>
#include <ranges>
#include <vector>

#include "cmake/target_rewrite.h"

namespace agentic_cmake::cmake {

namespace {

// The lines of `text`, without their `\n`.
std::vector<std::string_view> lines_of(std::string_view text) {
    std::vector<std::string_view> lines;
    for (const auto line : std::views::split(text, '\n')) {
        lines.emplace_back(line.begin(), line.end());
    }
    return lines;
}

std::size_t indentation(std::string_view line) { return std::min(line.find_first_not_of(" \t"), line.size()); }

bool is_blank(std::string_view line) { return indentation(line) == line.size(); }

bool is_comment(std::string_view line) { return line.substr(indentation(line)).starts_with('#'); }

std::string joined(const std::vector<std::string_view>& lines, std::size_t indent) {
    std::string text;
    for (const auto line : lines) {
        text.append(text.empty() ? "" : "\n").append(line.substr(indent));
    }
    return text;
}

}  // namespace

std::string kept_lines(std::string_view text, const LineRange& range, const std::set<int>& excluded) {
    const auto lines = lines_of(text);
    std::vector<std::string_view> kept;
    auto common = std::string_view::npos;
    for (int line = std::max(range.first_line, 1); line <= std::min(range.last_line, static_cast<int>(lines.size()));
         ++line) {
        const auto content = lines[static_cast<std::size_t>(line - 1)];
        if (!is_blank(content) && !excluded.contains(line)) {
            kept.push_back(content);
            common = std::min(common, indentation(content));
        }
    }
    return joined(kept, kept.empty() ? 0 : common);
}

std::optional<CommentLines> comment_above(std::string_view text, int line) {
    const auto lines = lines_of(text);
    if (line > static_cast<int>(lines.size())) {
        return std::nullopt;
    }
    auto first = line;
    while (first > 1 && is_comment(lines[static_cast<std::size_t>(first - 2)])) {
        --first;
    }
    if (first == line) {
        return std::nullopt;
    }
    const std::vector<std::string_view> comment(lines.begin() + (first - 1), lines.begin() + (line - 1));
    return CommentLines{.first_line = first, .text = joined(comment, 0)};
}

bool is_blank_line(std::string_view text, int line) {
    const auto lines = lines_of(text);
    return line >= 1 && line <= static_cast<int>(lines.size()) && is_blank(lines[static_cast<std::size_t>(line - 1)]);
}

}  // namespace agentic_cmake::cmake
