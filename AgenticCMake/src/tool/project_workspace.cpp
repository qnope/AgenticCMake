#include "tool/project_workspace.h"

#include <algorithm>
#include <iterator>
#include <set>
#include <string_view>
#include <utility>

#include "cmake/call_extent.h"
#include "cmake/option_edit.h"
#include "cmake/target_rewrite.h"

namespace agentic_cmake::tool {

namespace {

int line_count(std::string_view text) { return static_cast<int>(std::ranges::count(text, '\n')) + 1; }

// The 1-based lines covered by the calls of `text` that start on `first_lines`.
std::set<int> covered_lines(std::string_view text, const std::vector<int>& first_lines) {
    std::set<int> lines;
    for (const int first : first_lines) {
        for (int line = first; line <= cmake::call_last_line(text, first).value_or(first - 1); ++line) {
            lines.insert(line);
        }
    }
    return lines;
}

}  // namespace

WorkingFile::WorkingFile(std::optional<std::string> old_text)
    : old_text_{std::move(old_text)}, text_{old_text_.value_or("")} {
    for (int line = 1; line <= line_count(text_); ++line) {
        line_of_.push_back(line);
    }
}

void WorkingFile::set_text(std::string text) {
    text_ = std::move(text);
    written_ = true;
}

void WorkingFile::rewrite(const cmake::TargetCallLines& original, const std::vector<std::string>& calls) {
    cmake::TargetCallLines current{.add_line = current_line(original.add_line), .call_lines = {}, .chain_ranges = {}};
    std::ranges::transform(original.call_lines, std::back_inserter(current.call_lines),
                           [&](int line) { return current_line(line); });
    std::ranges::transform(original.chain_ranges, std::back_inserter(current.chain_ranges),
                           [&](const cmake::LineRange& range) {
                               return cmake::LineRange{.first_line = current_line(range.first_line),
                                                       .last_line = current_line(range.last_line)};
                           });
    auto first_lines = current.call_lines;
    first_lines.push_back(current.add_line);
    auto removed = covered_lines(text_, first_lines);
    for (const auto& range : current.chain_ranges) {
        for (int line = range.first_line; line <= range.last_line; ++line) {
            removed.insert(line);
        }
    }
    const auto inserted = std::ranges::fold_left(
        calls, 0, [](int count, const std::string& call) { return count + line_count(call); });
    set_text(cmake::rewrite_target(text_, current, calls));
    move_lines(removed, current.add_line, inserted);
}

void WorkingFile::replace_option(int original, const std::optional<cmake::OptionCall>& option) {
    const auto first = current_line(original);
    const auto removed = covered_lines(text_, {first});
    set_text(cmake::replace_option(text_, first, option));
    move_lines(removed, first, option ? 1 : 0);
}

void WorkingFile::move_lines(const std::set<int>& removed, int at, int inserted) {
    for (auto& line : line_of_) {
        const auto removed_before = static_cast<int>(std::distance(removed.begin(), removed.lower_bound(line)));
        line = removed.contains(line) ? 0 : line - removed_before + (line > at ? inserted : 0);
    }
}

int WorkingFile::current_line(int original) const {
    return original >= 1 && original <= static_cast<int>(line_of_.size()) ? line_of_[original - 1] : original;
}

WorkingFile& ProjectWorkspace::file(const std::string& path) {
    auto found = files_.find(path);
    if (found == files_.end()) {
        found = files_.emplace(path, WorkingFile{read_(path)}).first;
    }
    return found->second;
}

std::vector<FileChange> ProjectWorkspace::changes() const {
    std::vector<FileChange> result;
    for (const auto& [path, file] : files_) {
        if (file.changed()) {
            result.push_back({.path = path, .old_text = file.old_text(), .new_text = file.text()});
        }
    }
    return result;
}

}  // namespace agentic_cmake::tool
