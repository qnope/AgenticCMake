#include "presets/preset_edits.h"

#include "presets/presets_version.h"

#include <algorithm>
#include <cctype>
#include <format>
#include <span>
#include <utility>

namespace agentic_cmake::presets {

namespace {

constexpr int Indent = 2;
constexpr int NewFileVersion = 6;

bool is_blank(std::string_view text) {
    return std::ranges::all_of(text, [](char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; });
}

// The JSON of `text`, checked like read_presets_file does. A blank text is a
// new file of version 6.
std::expected<Json, std::string> parse(std::string_view text) {
    if (is_blank(text)) {
        return Json{{"version", NewFileVersion}};
    }
    return read_presets_file(text).transform([text](const PresetsFile&) { return Json::parse(text); });
}

std::string to_text(const Json& root) {
    return root.dump(Indent) + '\n';
}

bool is_named(const Json& preset, std::string_view name) {
    const auto found = preset.find("name");
    return found != preset.end() && found->is_string() && found->get_ref<const std::string&>() == name;
}

Json* find_preset(Json& root, PresetKind kind, std::string_view name) {
    const auto list = root.find(kind_key(kind));
    if (list == root.end()) {
        return nullptr;
    }
    const auto preset = std::ranges::find_if(*list, [name](const Json& p) { return is_named(p, name); });
    return preset != list->end() ? &*preset : nullptr;
}

void set_field(Json& object, std::span<const std::string> path, const Json& value) {
    Json& field = object[path.front()];
    if (path.size() == 1) {
        field = value;
        return;
    }
    if (!field.is_object()) {
        field = Json::object();
    }
    set_field(field, path.subspan(1), value);
}

// Removes the field at `path`, and the objects of the path that it leaves empty.
void remove_field(Json& object, std::span<const std::string> path) {
    const auto field = object.find(path.front());
    if (field == object.end()) {
        return;
    }
    if (path.size() > 1 && field->is_object()) {
        remove_field(*field, path.subspan(1));
        if (!field->empty()) {
            return;
        }
    }
    object.erase(path.front());
}

std::string first_visible_configure_preset(const Json& root) {
    const auto list = root.find(kind_key(PresetKind::Configure));
    if (list == root.end()) {
        return {};
    }
    const auto visible = std::ranges::find_if(*list, [](const Json& p) { return !p.value("hidden", false); });
    return visible != list->end() ? visible->at("name").get<std::string>() : std::string{};
}

// The word that names a preset of `kind` in a message, such as "build".
std::string_view kind_word(PresetKind kind) {
    const std::string_view key = kind_key(kind);
    return key.substr(0, key.find("Presets"));
}

// The new preset, or a message when it cannot be valid: a build, test, package
// or workflow preset needs a configure preset that is not hidden.
std::expected<Json, std::string> new_preset(const Json& root, PresetKind kind, std::string_view name) {
    Json preset{{"name", name}};
    if (kind == PresetKind::Configure) {
        preset["binaryDir"] = "${sourceDir}/build/${presetName}";
        return preset;
    }
    const std::string configure = first_visible_configure_preset(root);
    if (configure.empty()) {
        return std::unexpected{std::format("a {} preset needs a configure preset first", kind_word(kind))};
    }
    if (kind == PresetKind::Workflow) {
        preset["steps"] = Json::array({Json{{"type", "configure"}, {"name", configure}}});
    } else {
        preset["configurePreset"] = configure;
    }
    return preset;
}

// The version a new preset of `kind` needs: its kind's array, and for a
// configure preset 3, the first version where "generator" is optional.
int version_needed_by_new_preset(PresetKind kind) {
    constexpr int ConfigureWithoutGeneratorVersion = 3;
    const int kind_version = version_needed_by(kind_key(kind));
    return kind == PresetKind::Configure ? std::max(kind_version, ConfigureWithoutGeneratorVersion) : kind_version;
}

} // namespace

EditResult apply_field_change(std::string_view text, const FieldChange& change) {
    auto root = parse(text);
    if (!root) {
        return std::unexpected{std::move(root.error())};
    }
    Json* preset = find_preset(*root, change.kind, change.preset);
    if (preset == nullptr) {
        return std::unexpected{
            std::format(R"(in CMakePresets.json, "{}" has no preset named "{}")", kind_key(change.kind), change.preset)};
    }
    if (change.path.empty()) {
        return std::unexpected{std::string{"the field to change has no name"}};
    }
    if (change.value) {
        set_field(*preset, change.path, *change.value);
    } else {
        remove_field(*preset, change.path);
    }
    return to_text(with_version_at_least(std::move(*root), version_needed_by(change.path.front())));
}

EditResult add_preset(std::string_view text, PresetKind kind, std::string_view name) {
    if (is_blank(name)) {
        return std::unexpected{std::string{"a preset needs a name"}};
    }
    auto root = parse(text);
    if (!root) {
        return std::unexpected{std::move(root.error())};
    }
    if (find_preset(*root, kind, name) != nullptr) {
        return std::unexpected{
            std::format(R"(a preset named "{}" already exists in "{}")", name, kind_key(kind))};
    }
    auto preset = new_preset(*root, kind, name);
    if (!preset) {
        return std::unexpected{std::move(preset.error())};
    }
    Json& list = (*root)[kind_key(kind)];
    if (list.is_null()) {
        list = Json::array();
    }
    list.push_back(std::move(*preset));
    return to_text(with_version_at_least(std::move(*root), version_needed_by_new_preset(kind)));
}

} // namespace agentic_cmake::presets
