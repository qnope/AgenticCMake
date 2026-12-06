#include "loader/static_reader.h"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <filesystem>
#include <optional>
#include <string_view>
#include <utility>

#include <QCoreApplication>
#include <QString>

#include "cmake/command_parser.h"
#include "cmake/condition.h"
#include "loader/static_commands.h"
#include "loader/static_conditions.h"
#include "loader/static_options.h"
#include "loader/static_scopes.h"
#include "loader/static_target_settings.h"
#include "loader/static_targets.h"

namespace agentic_cmake::loader {
namespace {

// Bounds the nesting of the files read, so that a file that includes itself cannot loop forever.
constexpr int MaxFileDepth = 100;

std::string normal_path(const std::filesystem::path& path) {
    return path.lexically_normal().generic_string();
}

std::string parent_folder(const std::string& path) {
    const auto parent = std::filesystem::path{path}.parent_path();
    return parent.empty() ? std::string{"."} : normal_path(parent);
}

// The absolute value that cmake gives the project folder `relative`.
std::string source_dir(const std::string& relative) {
    return relative == "." ? std::string{SourceRootPlaceholder} : std::string{SourceRootPlaceholder} + "/" + relative;
}

std::string tr(const char* text, const std::string& argument) {
    return QCoreApplication::translate("StaticReader", text).arg(QString::fromStdString(argument)).toStdString();
}

// Reads the project once. `set_names` holds the names that the project's files set (found by an
// earlier reading): such a name out of scope is undefined in the conditions, not undecided; `option_names`
// the options that an earlier reading declared.
class Reader {
public:
    Reader(const FileReader& read_file, cmake::VariableNames set_names, cmake::OptionNames option_names)
        : read_file_{read_file}, option_names_{std::move(option_names)} {
        state_.set_names = std::move(set_names);
    }

    // The names of the options declared so far.
    [[nodiscard]] const cmake::OptionNames& option_names() const { return option_names_; }

    // The names set in a scope and never beyond it (cache, option, PARENT_SCOPE), once read_root() ran.
    [[nodiscard]] const cmake::VariableNames& scoped_names() const { return scoped_names_; }

    std::expected<StaticProject, std::string> read_root() {
        const auto calls = open("CMakeLists.txt");
        if (!calls) {
            return std::unexpected{tr("Cannot read the root CMakeLists.txt: %1", missing_.back().error)};
        }
        state_.directories.push_back(model::Directory{.source_path = "."});
        Scope scope{.directory = 0, .directory_path = ".", .list_file = "CMakeLists.txt"};
        for (const auto* name : {"CMAKE_SOURCE_DIR", "CMAKE_CURRENT_SOURCE_DIR", "CMAKE_CURRENT_LIST_DIR"}) {
            scope.variables.insert_or_assign(name, std::string{SourceRootPlaceholder});
            scope.normal_names.insert(name);
        }
        run(*calls, 0, calls->size(), scope);
        std::ranges::set_difference(state_.scoped_names, state_.shared_names,
                                    std::inserter(scoped_names_, scoped_names_.end()));
        auto entries = state_.entries;
        const auto built = build_project(std::move(state_));
        return StaticProject{.project = built.with_options(options_),
                             .variables = std::move(entries),
                             .texts = std::move(texts_),
                             .missing_files = std::move(missing_)};
    }

private:
    // The calls of the file at `path`, keeping its text; a file that cannot be read is listed as missing.
    std::optional<Calls> open(const std::string& path) {
        auto text = depth_ < MaxFileDepth ? read_file_(path) : std::unexpected{tr("%1 includes itself", path)};
        if (!text) {
            missing_.push_back({.path = path, .error = std::move(text.error())});
            return std::nullopt;
        }
        auto calls = cmake::parse_commands(*text);
        texts_.insert_or_assign(path, std::move(*text));
        return calls;
    }

    // Reads the calls of another file, out of the blocks of the file that reads it.
    void run_file(const Calls& calls, Scope& scope) {
        ++depth_;
        const auto in_block = std::exchange(scope.in_block, false);
        run(calls, 0, calls.size(), scope);
        scope.in_block = in_block;
        --depth_;
    }

    void run(const Calls& calls, std::size_t begin, std::size_t end, Scope& scope) {
        for (auto index = begin; index < end; ++index) {
            const auto& name = calls[index].name;
            if (name == "if") {
                index = run_if(calls, index, end, scope);
            } else if (name == "function" || name == "macro" || name == "foreach" || name == "while") {
                const auto body_end = block_end(calls, index, end, name, "end" + name);
                read_block_settings(calls, index + 1, body_end, scope);
                index = body_end;
            } else if (name == "option") {
                declare_option(calls[index], scope);
                run_command(calls[index], scope, state_);
            } else if (name == "add_subdirectory") {
                add_subdirectory(calls[index], scope);
            } else if (name == "include") {
                include(calls[index], scope);
            } else {
                run_command(calls[index], scope, state_);
            }
        }
    }

    // Adds the values of the `target_*` calls and the aliases of a foreach(), while(), function() or macro()
    // body, which is not run, as locked declared settings; any other call of the body does nothing.
    void read_block_settings(const Calls& calls, std::size_t begin, std::size_t end, const Scope& scope) {
        auto body = scope;
        body.in_block = true;
        for (auto index = begin; index < end; ++index) {
            const auto& call = calls[index];
            const auto adds = call.name == "add_library" || call.name == "add_executable";
            if (!is_settings_command(call.name) && !adds) {
                continue;
            }
            const auto values = expand_values(call.arguments, body, state_.set_names);
            if (values.items.empty()) {
                continue;
            }
            if (!adds) {
                run_settings(call, values, body, state_);
            } else if (is_alias(values)) {
                declare_alias(call, values, body, state_);
            }
        }
    }

    // Adds the option that `call` declares, unless an option of that name is already declared.
    void declare_option(const cmake::CommandCall& call, const Scope& scope) {
        auto option = declared_option(call, expand_values(call.arguments, scope, state_.set_names), scope.list_file,
                                      scope.in_block);
        if (option && !std::ranges::contains(options_, option->name, &model::DeclaredOption::name)) {
            option_names_.insert(option->name);
            options_.push_back(std::move(*option));
        }
    }

    // Reads the first branch decided true; from an undecided condition on, reads every branch from the
    // scope before the if() as conditional, and forgets the variables they change. An add_subdirectory() alone
    // in a recognized block is read even when its condition is false, and its directory records the condition.
    // In a block that holds an add_subdirectory(), the other branches are read too, as not run (see
    // read_not_run), so that their directories are listed. Gives the index of the endif.
    std::size_t run_if(const Calls& calls, std::size_t begin, std::size_t end, Scope& scope) {
        const auto branches = if_branches(calls, begin, end);
        if (run_recognized_chain(calls, branches, scope)) {
            return branches.endif;
        }
        const auto subdirectory_condition = subdirectory_block_condition(calls, branches, option_names_);
        const bool reads_every_branch = holds_subdirectory(calls, begin, branches.endif);
        const auto first_directory = state_.directories.size();
        std::vector<Scope> outcomes;
        bool decided = false;
        for (std::size_t branch = 0; branch < branches.heads.size(); ++branch) {
            const auto head = branches.heads[branch];
            const auto body_end = branch + 1 < branches.heads.size() ? branches.heads[branch + 1] : branches.endif;
            const auto condition = branch_condition(calls[head], scope, subdirectory_condition.has_value());
            if (decided || (outcomes.empty() && condition == cmake::Condition::False)) {
                if (reads_every_branch) {
                    read_not_run(calls, head + 1, body_end, scope);
                }
            } else if (!outcomes.empty() || condition == cmake::Condition::Undecided) {
                auto& outcome = outcomes.emplace_back(scope);
                outcome.conditional = true;
                outcome.in_block = true;
                run(calls, head + 1, body_end, outcome);
                outcome.in_block = scope.in_block;
            } else {
                const auto in_block = std::exchange(scope.in_block, true);
                run(calls, head + 1, body_end, scope);
                scope.in_block = in_block;
                decided = true;
            }
        }
        if (!outcomes.empty()) {
            scope = merge_undecided_branches(std::move(scope), outcomes);
        }
        if (subdirectory_condition && first_directory < state_.directories.size() && !scope.in_block &&
            in_directory_file(scope)) {
            state_.directories[first_directory].condition = subdirectory_condition;
            state_.directories[first_directory].condition_editable = true;
        }
        return branches.endif;
    }

    // The condition of the branch that starts at `head`; a false one is undecided for an add_subdirectory() alone
    // in a recognized block (`lone_subdirectory`).
    [[nodiscard]] cmake::Condition branch_condition(const cmake::CommandCall& head, const Scope& scope,
                                                    bool lone_subdirectory) const {
        if (head.name == "else") {
            return cmake::Condition::True;
        }
        const auto condition = cmake::evaluate_condition(head.arguments, scope.variables, known_names(scope));
        return lone_subdirectory && condition == cmake::Condition::False ? cmake::Condition::Undecided : condition;
    }

    // Whether the calls from `begin` to `end` hold an add_subdirectory(), at any depth.
    static bool holds_subdirectory(const Calls& calls, std::size_t begin, std::size_t end) {
        return std::ranges::contains(calls.begin() + static_cast<std::ptrdiff_t>(begin),
                                     calls.begin() + static_cast<std::ptrdiff_t>(end), std::string{"add_subdirectory"},
                                     &cmake::CommandCall::name);
    }

    // Reads the add_subdirectory() calls of a branch that cmake does not run, in its nested if() blocks too,
    // from a copy of `scope`: their directories and targets are conditional and not editable; the other calls
    // of the branch are not read.
    void read_not_run(const Calls& calls, std::size_t begin, std::size_t end, const Scope& scope) {
        auto branch = scope;
        branch.conditional = true;
        branch.in_block = true;
        for (auto index = begin; index < end; ++index) {
            const auto& name = calls[index].name;
            if (name == "function" || name == "macro" || name == "foreach" || name == "while") {
                index = block_end(calls, index, end, name, "end" + name);
            } else if (name == "add_subdirectory") {
                add_subdirectory(calls[index], branch);
            }
        }
    }

    // Reads the if() block `branches` as a chain of a target (see run_chain) when it is outside any other block
    // and recognized_chain recognizes it; gives whether it did.
    bool run_recognized_chain(const Calls& calls, const IfBranches& branches, const Scope& scope) {
        const auto chain = scope.in_block ? std::nullopt : recognized_chain(calls, branches, option_names_);
        if (!chain) {
            return false;
        }
        const auto text = texts_.find(scope.list_file);
        const auto lines = chain_lines(calls, branches, scope.list_file, text == texts_.end() ? "" : text->second);
        return run_chain(calls, branches, *chain, lines, scope, state_);
    }

    // Whether `scope` reads the CMakeLists.txt of its directory, not an included file.
    static bool in_directory_file(const Scope& scope) {
        return scope.list_file == normal_path(std::filesystem::path{scope.directory_path} / "CMakeLists.txt");
    }

    // The names that a condition in `scope` reads as undefined when they are not in scope.
    [[nodiscard]] cmake::VariableNames known_names(const Scope& scope) const {
        auto names = state_.set_names;
        names.insert(scope.undefined_names.begin(), scope.undefined_names.end());
        for (const auto& name : scope.unknown_names) {
            names.erase(name);
        }
        return names;
    }

    // The path relative to the project root of the path `written` in `scope`, or nothing outside the root.
    std::optional<std::string> project_path(const std::string& written, const Scope& scope) {
        if (written.starts_with(SourceRootPlaceholder)) {
            const auto relative = std::string_view{written}.substr(SourceRootPlaceholder.size());
            return normal_path(std::filesystem::path{"."} / relative.substr(relative.starts_with('/') ? 1 : 0));
        }
        const auto path = normal_path(std::filesystem::path{scope.directory_path} / written);
        if (std::filesystem::path{written}.has_root_path() || path == ".." || path.starts_with("../")) {
            missing_.push_back({.path = written, .error = tr("%1 is outside the project", written)});
            return std::nullopt;
        }
        return path;
    }

    // The path written first in `call`; one that depends on an unknown value is listed as missing, raw,
    // followed by `file`.
    std::optional<std::string> path_argument(const cmake::CommandCall& call, const Scope& scope, std::string_view file) {
        const auto args = expand_values(call.arguments, scope, state_.set_names);
        if (!args.items.empty() && args.unknown.front()) {
            const auto path = args.items.front() + std::string{file};
            missing_.push_back({.path = path, .error = tr("The path of %1 depends on a value that cannot be decided "
                                                          "without cmake", path)});
        }
        return args.items.empty() || args.unknown.front() ? std::nullopt : std::optional{args.items.front()};
    }

    // Reads `folder/CMakeLists.txt` with a copy of the variables, as a child directory of the scope's; the
    // cache changes of the child then reach the scope.
    void add_subdirectory(const cmake::CommandCall& call, Scope& scope) {
        const auto written = path_argument(call, scope, "/CMakeLists.txt");
        const auto folder = written ? project_path(*written, scope) : std::nullopt;
        if (!folder) {
            return;
        }
        const auto list_file = normal_path(std::filesystem::path{*folder} / "CMakeLists.txt");
        const auto calls = open(list_file);
        if (!calls) {
            return;
        }
        const auto index = state_.directories.size();
        state_.directories.push_back(model::Directory{.source_path = *folder,
                                                      .parent = scope.directory,
                                                      .condition_editable = !scope.in_block && in_directory_file(scope)});
        state_.directories.at(scope.directory).subdirectories.push_back(index);
        auto child = scope;
        child.parent_values.clear();
        child.parent_unknown_names.clear();
        child.directory = index;
        child.directory_path = *folder;
        child.list_file = list_file;
        child.variables.insert_or_assign("CMAKE_CURRENT_SOURCE_DIR", source_dir(*folder));
        child.variables.insert_or_assign("CMAKE_CURRENT_LIST_DIR", source_dir(*folder));
        run_file(*calls, child);
        scope = merge_child_directory(std::move(scope), child);
    }

    // Reads a file in the same scope; a module name (no folder, no .cmake extension) reads nothing.
    void include(const cmake::CommandCall& call, Scope& scope) {
        const auto written = path_argument(call, scope, "");
        if (!written || (!written->contains('/') && !written->ends_with(".cmake"))) {
            return;
        }
        const auto path = project_path(*written, scope);
        const auto calls = path ? open(*path) : std::nullopt;
        if (!calls) {
            return;
        }
        const auto list_dir = scope.variables["CMAKE_CURRENT_LIST_DIR"];
        const auto list_file = std::exchange(scope.list_file, *path);
        scope.variables.insert_or_assign("CMAKE_CURRENT_LIST_DIR", source_dir(parent_folder(*path)));
        run_file(*calls, scope);
        scope.variables.insert_or_assign("CMAKE_CURRENT_LIST_DIR", list_dir);
        scope.list_file = list_file;
    }

    const FileReader& read_file_;
    cmake::OptionNames option_names_;
    std::vector<model::DeclaredOption> options_;
    cmake::VariableNames scoped_names_;
    ReadState state_;
    FileTexts texts_;
    std::vector<MissingFile> missing_;
    int depth_ = 0;
};

// A reader that gives the texts and errors of the files that `read` holds, and reads the others.
FileReader reread(const StaticProject& read, const FileReader& read_file) {
    return [&](std::string_view path) -> std::expected<std::string, std::string> {
        if (const auto text = read.texts.find(path); text != read.texts.end()) {
            return text->second;
        }
        const auto missing = std::ranges::find(read.missing_files, path, &MissingFile::path);
        return missing == read.missing_files.end() ? read_file(path) : std::unexpected{missing->error};
    };
}

}  // namespace

// Two readings: the first finds the names that the files set, the second reads the project knowing them,
// from the texts of the first.
std::expected<StaticProject, std::string> read_project_statically(const FileReader& read_file) {
    Reader first{read_file, {}, {}};
    const auto first_read = first.read_root();
    if (!first_read) {
        return first_read;
    }
    return Reader{reread(*first_read, read_file), first.scoped_names(), first.option_names()}.read_root();
}

StaticProjectSource::StaticProjectSource(FileReader read_file) : read_file_{std::move(read_file)} {}

std::expected<SourcedProject, LoadError> StaticProjectSource::load() const {
    return read_project_statically(read_file_)
        .transform([](StaticProject read) {
            return SourcedProject{.project = std::move(read.project),
                                  .variables = std::move(read.variables),
                                  .texts = std::move(read.texts),
                                  .missing_files = std::move(read.missing_files),
                                  .build_folder = std::nullopt,
                                  .read_only = true};
        })
        .transform_error([](std::string error) { return LoadError{.message = std::move(error)}; });
}

}  // namespace agentic_cmake::loader
