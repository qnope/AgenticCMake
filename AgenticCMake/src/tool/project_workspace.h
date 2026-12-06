#pragma once

#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "tool/fwd_decls.h"
#include "tool/project_writer.h"

namespace agentic_cmake::cmake {
struct TargetCallLines;
struct PlacedBlock;
struct OptionCall;
}

namespace agentic_cmake::tool {

// A file of the project being changed: its text before (none for a new file), its current text, and where each
// of its original lines is now.
class WorkingFile {
public:
    explicit WorkingFile(std::optional<std::string> old_text);

    [[nodiscard]] const std::optional<std::string>& old_text() const { return old_text_; }
    [[nodiscard]] const std::string& text() const { return text_; }
    // True when the file must be written: a new file that was given a text, or a text that changed.
    [[nodiscard]] bool changed() const { return old_text_ ? *old_text_ != text_ : written_; }
    void set_text(std::string text);

    // Rewrites a target (B6) whose calls start on the `original` lines of the text before, so that several
    // targets of one file are rewritten with the lines read from the file before; each of `placed` is written at
    // its original line.
    void rewrite(const cmake::TargetCallLines& original, const std::vector<std::string>& calls,
                 const std::vector<cmake::PlacedBlock>& placed);

    // Replaces the `option()` call that starts on the `original` line of the text before by `option`, or removes
    // it when there is none (B8).
    void replace_option(int original, const std::optional<cmake::OptionCall>& option);
    // Removes the lines of the call that starts on the `original` line of the text before, and nothing else.
    void remove_call(int original);

private:
    [[nodiscard]] int current_line(int original) const;
    // A number of lines written at a current line.
    struct Insertion {
        int at = 0;
        int count = 0;
    };
    // Moves the original lines once the current lines `removed` are gone and the `insertions` are written.
    void move_lines(const std::set<int>& removed, const std::vector<Insertion>& insertions);

    std::optional<std::string> old_text_;
    std::string text_;
    bool written_ = false;
    // The current line of each original line, 0 for a removed one.
    std::vector<int> line_of_;
};

// The files of the project being changed, each read when first used.
class ProjectWorkspace {
public:
    explicit ProjectWorkspace(ReadFile read) : read_{std::move(read)} {}

    WorkingFile& file(const std::string& path);

    // The changes of the files that must be written, in the order of their paths.
    [[nodiscard]] std::vector<FileChange> changes() const;

private:
    ReadFile read_;
    std::map<std::string, WorkingFile, std::less<>> files_;
};

}  // namespace agentic_cmake::tool
