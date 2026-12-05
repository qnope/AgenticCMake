#include "presets/preset_condition.h"

#include <nlohmann/json.hpp>

#include <algorithm>

namespace agentic_cmake::presets {

namespace {

std::optional<ConditionType> type_of(const Json& condition) {
    const auto type = condition.find("type");
    if (type == condition.end() || !type->is_string()) {
        return std::nullopt;
    }
    const auto found = std::ranges::find(AllConditionTypes, type->get_ref<const std::string&>(), condition_type_name);
    return found == AllConditionTypes.end() ? std::nullopt : std::optional{*found};
}

// Whether the condition has exactly "type" and the fields of its type, each of the JSON type the form holds.
bool fits_form(const Json& condition, ConditionType type) {
    const auto field = [&](const char* key) {
        const auto found = condition.find(key);
        return found == condition.end() ? Json{} : *found;
    };
    const auto has_string = [&](const char* key) { return field(key).is_string(); };
    const auto has_string_list = [&](const char* key) {
        const Json list = field(key);
        return list.is_array() && std::ranges::all_of(list, [](const Json& entry) { return entry.is_string(); });
    };
    switch (type) {
    case ConditionType::Equals:
    case ConditionType::NotEquals: return condition.size() == 3 && has_string("lhs") && has_string("rhs");
    case ConditionType::InList:
    case ConditionType::NotInList: return condition.size() == 3 && has_string("string") && has_string_list("list");
    case ConditionType::Matches:
    case ConditionType::NotMatches: return condition.size() == 3 && has_string("string") && has_string("regex");
    case ConditionType::Const: return condition.size() == 2 && field("value").is_boolean();
    }
    return false;
}

} // namespace

std::string_view condition_type_name(ConditionType type) {
    switch (type) {
    case ConditionType::Equals: return "equals";
    case ConditionType::NotEquals: return "notEquals";
    case ConditionType::InList: return "inList";
    case ConditionType::NotInList: return "notInList";
    case ConditionType::Matches: return "matches";
    case ConditionType::NotMatches: return "notMatches";
    case ConditionType::Const: return "const";
    }
    return {};
}

std::optional<ConditionForm> condition_form(const Json& condition) {
    if (!condition.is_object()) {
        return std::nullopt;
    }
    const auto type = type_of(condition);
    if (!type || !fits_form(condition, *type)) {
        return std::nullopt;
    }
    const auto text = [&](const char* key) { return condition.value(key, std::string{}); };
    return ConditionForm{.type = *type,
                         .lhs = text("lhs"),
                         .rhs = text("rhs"),
                         .string = text("string"),
                         .list = condition.value("list", std::vector<std::string>{}),
                         .regex = text("regex"),
                         .value = condition.value("value", false)};
}

Json condition_json(const ConditionForm& form) {
    Json condition = Json::object();
    condition["type"] = condition_type_name(form.type);
    switch (form.type) {
    case ConditionType::Equals:
    case ConditionType::NotEquals:
        condition["lhs"] = form.lhs;
        condition["rhs"] = form.rhs;
        break;
    case ConditionType::InList:
    case ConditionType::NotInList:
        condition["string"] = form.string;
        condition["list"] = form.list;
        break;
    case ConditionType::Matches:
    case ConditionType::NotMatches:
        condition["string"] = form.string;
        condition["regex"] = form.regex;
        break;
    case ConditionType::Const: condition["value"] = form.value; break;
    }
    return condition;
}

std::string condition_text(const Json& condition) { return condition.dump(2); }

} // namespace agentic_cmake::presets
