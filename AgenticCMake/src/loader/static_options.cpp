#include "loader/static_options.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace agentic_cmake::loader {
namespace {

bool has_variable(const cmake::Argument& argument) {
    return argument.kind != cmake::ArgumentKind::Bracket && argument.value.contains("${");
}

// Whether `value` is a true constant of CMake: ON, YES, TRUE, Y or a non-zero number.
bool is_on(std::string value) {
    std::ranges::transform(value, value.begin(), [](unsigned char c) { return std::toupper(c); });
    constexpr std::array<std::string_view, 4> TrueConstants{"ON", "YES", "TRUE", "Y"};
    if (std::ranges::contains(TrueConstants, value)) {
        return true;
    }
    return !value.empty() && std::ranges::all_of(value, [](unsigned char c) { return std::isdigit(c); }) &&
           std::ranges::any_of(value, [](char c) { return c != '0'; });
}

bool is_option_call(const cmake::CommandCall& call, std::string_view file, const model::DeclaredOption& option) {
    return call.name == "option" && file == option.file && call.line == option.line;
}

bool is_recognized_condition(const cmake::CommandCall& call, const cmake::OptionNames& declared_options) {
    return (call.name == "if" || call.name == "elseif") &&
           cmake::parse_block_condition(call.arguments, declared_options).has_value();
}

bool names_option(const cmake::CommandCall& call, std::string_view name) {
    const auto tests_names = call.name == "if" || call.name == "elseif" || call.name == "while";
    const auto reference = "${" + std::string{name} + "}";
    return std::ranges::any_of(call.arguments, [&](const cmake::Argument& argument) {
        return (tests_names && argument.kind == cmake::ArgumentKind::Unquoted && argument.value == name) ||
               (argument.kind != cmake::ArgumentKind::Bracket && argument.value.contains(reference));
    });
}

// The `CMakeLists.txt` of the subdirectory that `call`, an add_subdirectory() of `file`, reads; none for
// another call or a path written with a variable.
std::optional<std::string> subdirectory_file(const cmake::CommandCall& call, const ListFile& file) {
    if (call.name != "add_subdirectory" || call.arguments.empty() || has_variable(call.arguments.front())) {
        return std::nullopt;
    }
    const auto directory = std::filesystem::path{file.path}.parent_path() / call.arguments.front().value;
    return (directory / "CMakeLists.txt").lexically_normal().generic_string();
}

// The locked uses of an option, read in the order of cmake: the calls of a file in order, the file of a
// subdirectory at its add_subdirectory() call.
class LockedUseReader {
public:
    LockedUseReader(std::span<const ListFile> files, const model::DeclaredOption& option,
                    const cmake::OptionNames& declared_options)
        : files_{files}, option_{option}, declared_options_{declared_options} {}

    // The uses of the files read from the top-level `CMakeLists.txt`, then of the files it does not reach.
    std::vector<OptionUse> uses() {
        const auto top = std::ranges::find(files_, std::string{"CMakeLists.txt"}, &ListFile::path);
        if (top != files_.end()) {
            read(*top);
        }
        for (const auto& file : files_) {
            read(file);
        }
        return std::move(uses_);
    }

private:
    void read(const ListFile& file) {
        if (std::ranges::contains(read_, &file)) {
            return;
        }
        read_.push_back(&file);
        for (const auto& call : cmake::parse_commands(file.text)) {
            if (!is_option_call(call, file.path, option_) && !is_recognized_condition(call, declared_options_) &&
                names_option(call, option_.name)) {
                uses_.push_back({.file = file.path, .line = call.line});
            }
            const auto path = subdirectory_file(call, file);
            const auto found = path ? std::ranges::find(files_, *path, &ListFile::path) : files_.end();
            if (found != files_.end()) {
                read(*found);
            }
        }
    }

    std::span<const ListFile> files_;
    const model::DeclaredOption& option_;
    const cmake::OptionNames& declared_options_;
    std::vector<const ListFile*> read_;
    std::vector<OptionUse> uses_;
};

}  // namespace

std::optional<model::DeclaredOption> declared_option(const cmake::CommandCall& call, const Values& values,
                                                     std::string_view file, bool in_block) {
    if (values.items.empty() || values.unknown.front()) {
        return std::nullopt;
    }
    const auto written_with_variable =
        has_variable(call.arguments.front()) || (call.arguments.size() > 1 && has_variable(call.arguments[1]));
    return model::DeclaredOption{.name = values.items[0],
                                 .help = values.items.size() > 1 ? values.items[1] : "",
                                 .default_on = values.items.size() > 2 && is_on(values.items[2]),
                                 .file = std::string{file},
                                 .line = call.line,
                                 .editable = !in_block && !written_with_variable};
}

std::optional<cmake::BlockCondition> subdirectory_block_condition(const Calls& calls, const IfBranches& branches,
                                                                  const cmake::OptionNames& declared_options) {
    if (branches.heads.size() != 1 || branches.endif != branches.heads.front() + 2 || branches.endif >= calls.size() ||
        calls[branches.heads.front() + 1].name != "add_subdirectory") {
        return std::nullopt;
    }
    return cmake::parse_block_condition(calls[branches.heads.front()].arguments, declared_options);
}

std::vector<OptionUse> locked_option_uses(std::span<const ListFile> files, const model::DeclaredOption& option,
                                          const cmake::OptionNames& declared_options) {
    return LockedUseReader{files, option, declared_options}.uses();
}

}  // namespace agentic_cmake::loader
