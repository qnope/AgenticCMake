#include "ai/tool_arguments.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <utility>

#include "ai/ai_tool.h"
#include "cmake/block_condition.h"
#include "model/pending_project.h"
#include "model/project.h"
#include "model/qt_auto.h"
#include "model/target_settings.h"
#include "presets/presets_file.h"

namespace agentic_cmake::ai {

namespace {

using nlohmann::json;
using namespace std::string_literals;
using namespace std::string_view_literals;

// A JSON type an argument may have: its text in the refusal, and the check of a value.
struct JsonType {
    std::string_view text;
    bool (*matches)(const json& value);
};

bool is_array_of(const json& value, bool (json::*is_element)() const noexcept) {
    return value.is_array() && std::ranges::all_of(value, [&](const json& element) { return (element.*is_element)(); });
}

constexpr JsonType StringType{"a string", [](const json& value) { return value.is_string(); }};
constexpr JsonType IntegerType{"an integer", [](const json& value) { return value.is_number_integer(); }};
constexpr JsonType BooleanType{"a boolean", [](const json& value) { return value.is_boolean(); }};
constexpr JsonType StringsType{"an array of strings", [](const json& value) { return is_array_of(value, &json::is_string); }};
constexpr JsonType ObjectsType{"an array of objects", [](const json& value) { return is_array_of(value, &json::is_object); }};

std::string missing_argument(std::string_view name) { return "Missing argument " + std::string{name}; }

std::string wrong_type(std::string_view name, std::string_view type) {
    return "Argument " + std::string{name} + " must be " + std::string{type};
}

std::string not_one_of(std::string_view name, const std::vector<std::string>& values) {
    std::string texts;
    for (const auto& value : values) {
        texts += (texts.empty() ? "" : ", ") + value;
    }
    return "Argument " + std::string{name} + " must be one of: " + texts;
}

template <class T>
Argument<std::optional<T>> optional_argument(const json& arguments, std::string_view name, const JsonType& type) {
    const auto found = arguments.find(std::string{name});
    if (found == arguments.end()) {
        return std::nullopt;
    }
    if (!type.matches(*found)) {
        return std::unexpected(wrong_type(name, type.text));
    }
    return found->get<T>();
}

template <class T>
Argument<T> required(Argument<std::optional<T>> value, std::string_view name) {
    if (!value) {
        return std::unexpected(value.error());
    }
    if (!*value) {
        return std::unexpected(missing_argument(name));
    }
    return std::move(**value);
}

// The type of a property of a schema, when it is one that check_arguments checks.
std::optional<JsonType> schema_type(const json& property) {
    const auto type = property.value("type", ""s);
    if (type == "array") {
        const auto items = property.value("items", json::object()).value("type", ""s);
        return items == "string" ? std::optional{StringsType}
               : items == "object" ? std::optional{ObjectsType}
                                   : std::nullopt;
    }
    return type == "string" ? std::optional{StringType}
           : type == "integer" ? std::optional{IntegerType}
           : type == "boolean" ? std::optional{BooleanType}
                               : std::nullopt;
}

std::expected<void, std::string> check_property(std::string_view name, const json& property, const json& value) {
    if (const auto type = schema_type(property); type && !type->matches(value)) {
        return std::unexpected(wrong_type(name, type->text));
    }
    if (const auto values = property.find("enum"); values != property.end() && values->is_array()
                                                     && std::ranges::find(*values, value) == values->end()) {
        return std::unexpected(not_one_of(name, values->get<std::vector<std::string>>()));
    }
    return {};
}

// The snake_case text of each enumerator of an enumeration, in the order of the refusal.
template <class Enum>
struct EnumTexts;

template <class Enum, std::size_t Size>
using Texts = std::array<std::pair<std::string_view, Enum>, Size>;

template <>
struct EnumTexts<model::Visibility> {
    using enum model::Visibility;
    static constexpr Texts<model::Visibility, 4> values{
        {{"none"sv, None}, {"public"sv, Public}, {"private"sv, Private}, {"interface"sv, Interface}}};
};

template <>
struct EnumTexts<model::SettingCategory> {
    using enum model::SettingCategory;
    static constexpr Texts<model::SettingCategory, 8> values{
        {{"sources"sv, Sources}, {"include_directories"sv, IncludeDirectories},
         {"compile_definitions"sv, CompileDefinitions}, {"compile_options"sv, CompileOptions},
         {"compile_features"sv, CompileFeatures}, {"links"sv, Links}, {"aliases"sv, Aliases},
         {"precompile_headers"sv, PrecompileHeaders}}};
};

template <>
struct EnumTexts<model::TargetType> {
    using enum model::TargetType;
    static constexpr Texts<model::TargetType, 7> values{
        {{"executable"sv, Executable}, {"static_library"sv, StaticLibrary}, {"shared_library"sv, SharedLibrary},
         {"module_library"sv, ModuleLibrary}, {"object_library"sv, ObjectLibrary},
         {"interface_library"sv, InterfaceLibrary}, {"utility"sv, Utility}}};
};

template <>
struct EnumTexts<presets::PresetKind> {
    using enum presets::PresetKind;
    static constexpr Texts<presets::PresetKind, 5> values{{{"configure"sv, Configure}, {"build"sv, Build},
                                                           {"test"sv, Test}, {"package"sv, Package},
                                                           {"workflow"sv, Workflow}}};
};

template <>
struct EnumTexts<model::QtAuto> {
    using enum model::QtAuto;
    static constexpr Texts<model::QtAuto, 3> values{{{"automoc"sv, Moc}, {"autouic"sv, Uic}, {"autorcc"sv, Rcc}}};
};

template <>
struct EnumTexts<BlockKind> {
    using enum BlockKind;
    static constexpr Texts<BlockKind, 3> values{{{"none"sv, None}, {"new"sv, New}, {"branch"sv, Branch}}};
};

template <>
struct EnumTexts<cmake::Compiler> {
    using enum cmake::Compiler;
    static constexpr Texts<cmake::Compiler, 5> values{{{"msvc"sv, Msvc}, {"gnu"sv, Gnu}, {"clang"sv, Clang},
                                                       {"apple_clang"sv, AppleClang}, {"intel_llvm"sv, IntelLlvm}}};
};

template <>
struct EnumTexts<cmake::Platform> {
    using enum cmake::Platform;
    static constexpr Texts<cmake::Platform, 3> values{{{"windows"sv, Windows}, {"apple"sv, Apple}, {"linux"sv, Linux}}};
};

template <>
struct EnumTexts<cmake::Configuration> {
    using enum cmake::Configuration;
    static constexpr Texts<cmake::Configuration, 4> values{{{"debug"sv, Debug}, {"release"sv, Release},
                                                            {"rel_with_deb_info"sv, RelWithDebInfo},
                                                            {"min_size_rel"sv, MinSizeRel}}};
};

template <class Enum>
std::vector<std::string> enum_texts() {
    std::vector<std::string> texts;
    for (const auto& [text, value] : EnumTexts<Enum>::values) {
        texts.emplace_back(text);
    }
    return texts;
}

}  // namespace

Argument<json> parse_arguments(std::string_view text) {
    auto arguments = json::parse(text, nullptr, false);
    if (!arguments.is_object()) {
        return std::unexpected("The arguments are not a JSON object");
    }
    return arguments;
}

std::expected<void, std::string> check_arguments(const json& schema, const json& arguments) {
    for (const auto& name : schema.value("required", json::array())) {
        if (!arguments.contains(name)) {
            return std::unexpected(missing_argument(name.get<std::string>()));
        }
    }
    for (const auto& [name, property] : schema.value("properties", json::object()).items()) {
        if (const auto value = arguments.find(name); value != arguments.end()) {
            if (auto checked = check_property(name, property, *value); !checked) {
                return checked;
            }
        }
    }
    return {};
}

ToolResult call_tool(const AiTool& tool, tool::ProjectTools& tools, std::string_view arguments) {
    return parse_arguments(arguments).and_then([&](const json& parsed) {
        return check_arguments(tool.definition.parameters, parsed).and_then([&] { return tool.call(tools, parsed); });
    });
}

Argument<std::optional<std::string>> optional_string_argument(const json& arguments, std::string_view name) {
    return optional_argument<std::string>(arguments, name, StringType);
}

Argument<std::optional<std::int64_t>> optional_integer_argument(const json& arguments, std::string_view name) {
    return optional_argument<std::int64_t>(arguments, name, IntegerType);
}

Argument<std::optional<bool>> optional_boolean_argument(const json& arguments, std::string_view name) {
    return optional_argument<bool>(arguments, name, BooleanType);
}

Argument<std::optional<std::vector<std::string>>> optional_strings_argument(const json& arguments,
                                                                            std::string_view name) {
    return optional_argument<std::vector<std::string>>(arguments, name, StringsType);
}

Argument<std::optional<std::vector<json>>> optional_objects_argument(const json& arguments, std::string_view name) {
    return optional_argument<std::vector<json>>(arguments, name, ObjectsType);
}

Argument<std::string> string_argument(const json& arguments, std::string_view name) {
    return required(optional_string_argument(arguments, name), name);
}

Argument<std::int64_t> integer_argument(const json& arguments, std::string_view name) {
    return required(optional_integer_argument(arguments, name), name);
}

Argument<bool> boolean_argument(const json& arguments, std::string_view name) {
    return required(optional_boolean_argument(arguments, name), name);
}

Argument<std::vector<std::string>> strings_argument(const json& arguments, std::string_view name) {
    return required(optional_strings_argument(arguments, name), name);
}

Argument<std::vector<json>> objects_argument(const json& arguments, std::string_view name) {
    return required(optional_objects_argument(arguments, name), name);
}

template <class Enum>
Argument<std::optional<Enum>> optional_enum_argument(const json& arguments, std::string_view name) {
    return optional_string_argument(arguments, name).and_then([&](const auto& text) -> Argument<std::optional<Enum>> {
        if (!text) {
            return std::nullopt;
        }
        const auto& values = EnumTexts<Enum>::values;
        const auto found = std::ranges::find(values, *text, &std::pair<std::string_view, Enum>::first);
        if (found == values.end()) {
            return std::unexpected(not_one_of(name, enum_texts<Enum>()));
        }
        return found->second;
    });
}

template <class Enum>
Argument<Enum> enum_argument(const json& arguments, std::string_view name) {
    return required(optional_enum_argument<Enum>(arguments, name), name);
}

template <class Enum>
std::string enum_text(Enum value) {
    const auto& values = EnumTexts<Enum>::values;
    return std::string{std::ranges::find(values, value, &std::pair<std::string_view, Enum>::second)->first};
}

template <class Enum>
json enum_schema() {
    return json{{"type", "string"}, {"enum", enum_texts<Enum>()}};
}

// The enumerations of the tools: each one gets its four functions.
#define AGENTIC_CMAKE_ENUM_ARGUMENT(Enum)                                                                 \
    template Argument<Enum> enum_argument<Enum>(const json&, std::string_view);                          \
    template Argument<std::optional<Enum>> optional_enum_argument<Enum>(const json&, std::string_view);  \
    template std::string enum_text<Enum>(Enum);                                                           \
    template json enum_schema<Enum>();

AGENTIC_CMAKE_ENUM_ARGUMENT(model::Visibility)
AGENTIC_CMAKE_ENUM_ARGUMENT(model::SettingCategory)
AGENTIC_CMAKE_ENUM_ARGUMENT(model::TargetType)
AGENTIC_CMAKE_ENUM_ARGUMENT(presets::PresetKind)
AGENTIC_CMAKE_ENUM_ARGUMENT(model::QtAuto)
AGENTIC_CMAKE_ENUM_ARGUMENT(BlockKind)
AGENTIC_CMAKE_ENUM_ARGUMENT(cmake::Compiler)
AGENTIC_CMAKE_ENUM_ARGUMENT(cmake::Platform)
AGENTIC_CMAKE_ENUM_ARGUMENT(cmake::Configuration)

#undef AGENTIC_CMAKE_ENUM_ARGUMENT

}  // namespace agentic_cmake::ai
