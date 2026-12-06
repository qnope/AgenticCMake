#include "tool/alias_name.h"

#include <algorithm>
#include <ranges>

#include <QCoreApplication>
#include <QString>

#include "model/pending_project.h"
#include "model/project.h"

namespace agentic_cmake::tool {

namespace {

// Every message is translated in the context "AliasName".
constexpr const char* Context = "AliasName";
constexpr std::string_view Separator = "::";

std::unexpected<std::string> refused(const char* text) {
    return std::unexpected{QCoreApplication::translate(Context, text).toStdString()};
}

std::unexpected<std::string> refused(const char* text, std::string_view argument) {
    const auto qargument = QString::fromUtf8(argument.data(), static_cast<qsizetype>(argument.size()));
    return std::unexpected{QCoreApplication::translate(Context, text).arg(qargument).toStdString()};
}

bool is_alias_character(char character) {
    const auto is_letter_or_digit = (character >= 'A' && character <= 'Z') ||
                                    (character >= 'a' && character <= 'z') || (character >= '0' && character <= '9');
    return is_letter_or_digit || character == '_' || character == '.' || character == '+' || character == '-';
}

bool is_segment(std::string_view segment) {
    return !segment.empty() && std::ranges::all_of(segment, is_alias_character);
}

bool names_target_or_alias(const Project& project, std::string_view name) {
    const auto is_name = [name](const SettingValue& alias) { return alias.value == name; };
    const auto names_it = [name, &is_name](const Target& target) {
        return target.name == name || std::ranges::any_of(target.declared.aliases, is_name);
    };
    return project.aliases().contains(name) || std::ranges::any_of(project.targets(), names_it);
}

}  // namespace

std::expected<void, std::string> check_alias_segments(std::string_view name) {
    if (name.empty()) {
        return refused(QT_TRANSLATE_NOOP("AliasName", "The alias name is empty"));
    }
    if (!std::ranges::all_of(std::views::split(name, Separator), [](auto segment) { return is_segment(std::string_view{segment}); })) {
        return refused(QT_TRANSLATE_NOOP("AliasName", "The alias name has a character that CMake does not accept"));
    }
    return {};
}

std::expected<void, std::string> check_alias_name(const PendingProject& pending, std::string_view name) {
    if (auto checked = check_alias_segments(name); !checked) {
        return checked;
    }
    if (names_target_or_alias(pending.project, name)) {
        return refused(QT_TRANSLATE_NOOP("AliasName", "%1 is already a target or an alias"), name);
    }
    return {};
}

}  // namespace agentic_cmake::tool
