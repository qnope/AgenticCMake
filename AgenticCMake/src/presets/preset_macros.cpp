#include "presets/preset_macros.h"
#include "presets/presets_file.h"

#include <cctype>
#include <filesystem>
#include <utility>

namespace agentic_cmake::presets {

namespace {

// A macro of a value: its text from '$' to '}' and its parts.
struct Macro {
    std::string_view text;
    std::string_view prefix;
    std::string_view name;
};

// The macro that starts at `value[start]` ('$'), or nothing when no '{...}'
// follows a name made of letters.
std::optional<Macro> macro_at(std::string_view value, std::size_t start) {
    const auto open = value.find('{', start + 1);
    if (open == std::string_view::npos) {
        return std::nullopt;
    }
    const auto prefix = value.substr(start + 1, open - start - 1);
    for (const char letter : prefix) {
        if (!std::isalpha(static_cast<unsigned char>(letter))) {
            return std::nullopt;
        }
    }
    const auto close = value.find('}', open + 1);
    if (close == std::string_view::npos) {
        return std::nullopt;
    }
    return Macro{.text = value.substr(start, close - start + 1),
                 .prefix = prefix,
                 .name = value.substr(open + 1, close - open - 1)};
}

std::filesystem::path source_path(const MacroContext& context) {
    auto path = std::filesystem::path(context.source_dir);
    return path.has_filename() ? path : path.parent_path();
}

std::string process_variable(std::string_view name, const MacroContext& context) {
    if (!context.process_environment) {
        return {};
    }
    return context.process_environment(name).value_or(std::string{});
}

std::string environment_variable(std::string_view name, const MacroContext& context) {
    const auto own = context.environment.find(name);
    if (!own) {
        return process_variable(name, context);
    }
    if (!own->value.is_string()) {
        return {};
    }
    // The preset environment may use macros, but not itself.
    auto without_preset_environment = context;
    without_preset_environment.environment = {};
    return expand_macros(own->value.get<std::string>(), without_preset_environment);
}

std::optional<std::string> named_macro(std::string_view name, const MacroContext& context) {
    if (name == "sourceDir") return context.source_dir;
    if (name == "sourceParentDir") return source_path(context).parent_path().generic_string();
    if (name == "sourceDirName") return source_path(context).filename().generic_string();
    if (name == "presetName") return context.preset_name;
    if (name == "generator") return context.generator;
    if (name == "hostSystemName") return context.host_system_name;
    if (name == "fileDir") return context.file_dir;
    if (name == "dollar") return "$";
    if (name == "pathListSep") return context.host_system_name == "Windows" ? ";" : ":";
    return std::nullopt;
}

std::optional<std::string> macro_value(const Macro& macro, const MacroContext& context) {
    if (macro.prefix.empty()) {
        return named_macro(macro.name, context);
    }
    if (macro.prefix == "env") {
        return environment_variable(macro.name, context);
    }
    if (macro.prefix == "penv") {
        return process_variable(macro.name, context);
    }
    return std::nullopt;
}

std::string string_field(const ResolvedValues& fields, std::string_view key) {
    const auto found = fields.find(key);
    return found && found->value.is_string() ? found->value.get<std::string>() : std::string{};
}

} // namespace

std::string expand_macros(std::string_view value, const MacroContext& context) {
    std::string expanded;
    std::size_t position = 0;
    while (position < value.size()) {
        const auto dollar = value.find('$', position);
        expanded += value.substr(position, dollar - position);
        if (dollar == std::string_view::npos) {
            break;
        }
        const auto macro = macro_at(value, dollar);
        const auto replacement = macro ? macro_value(*macro, context) : std::nullopt;
        expanded += replacement ? *replacement : (macro ? macro->text : std::string_view{"$"});
        position = dollar + (macro ? macro->text.size() : 1);
    }
    return expanded;
}

std::expected<std::string, std::string> resolve_binary_dir(const std::vector<Preset>& configure_presets,
                                                           std::string_view name, const MacroHost& host) {
    auto resolved = resolve_preset(configure_presets, name);
    if (!resolved) {
        return std::unexpected(std::move(resolved.error()));
    }
    const auto binary_dir = resolved->fields.find("binaryDir");
    if (!binary_dir || !binary_dir->value.is_string()) {
        return std::unexpected(std::string{"no binaryDir"});
    }
    const MacroContext context{.source_dir = host.source_dir,
                               .file_dir = host.file_dir,
                               .preset_name = std::string{name},
                               .generator = string_field(resolved->fields, "generator"),
                               .host_system_name = host.host_system_name,
                               .environment = std::move(resolved->environment),
                               .process_environment = host.process_environment};
    const auto expanded = std::filesystem::path(expand_macros(binary_dir->value.get<std::string>(), context));
    if (expanded.is_absolute()) {
        return expanded.lexically_normal().generic_string();
    }
    return (std::filesystem::path(host.source_dir) / expanded).lexically_normal().generic_string();
}

} // namespace agentic_cmake::presets
