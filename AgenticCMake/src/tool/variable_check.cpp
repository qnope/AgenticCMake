#include "tool/variable_check.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <optional>
#include <string_view>

#include <QCoreApplication>
#include <QString>

#include "cmake/cmake_cache.h"

namespace agentic_cmake::tool {

namespace {

constexpr std::array<std::string_view, 3> TrueSpellings{"on", "true", "1"};
constexpr std::array<std::string_view, 3> FalseSpellings{"off", "false", "0"};

std::string lowercase(std::string text) {
    std::ranges::transform(text, text.begin(), [](unsigned char letter) { return std::tolower(letter); });
    return text;
}

// ON or OFF for a spelling of a boolean that the BOOL entries take, nothing for another text.
std::optional<std::string> normalized_bool(const std::string& value) {
    const auto lower = lowercase(value);
    if (std::ranges::contains(TrueSpellings, lower)) {
        return "ON";
    }
    if (std::ranges::contains(FalseSpellings, lower)) {
        return "OFF";
    }
    return std::nullopt;
}

std::string translated(const char* text, const std::string& name, const std::string& value = {}) {
    return QCoreApplication::translate("VariableCheck", text)
        .arg(QString::fromStdString(name), QString::fromStdString(value))
        .toStdString();
}

std::expected<std::string, std::string> normalized_value(const cmake::CacheEntry& entry, const std::string& value) {
    if (entry.type == "INTERNAL") {
        return std::unexpected{translated("%1 is an internal variable: it cannot be set", entry.name)};
    }
    if (entry.type != "BOOL") {
        return value;
    }
    if (auto normalized = normalized_bool(value)) {
        return *normalized;
    }
    return std::unexpected{translated("%1 is a BOOL: give ON or OFF, not \"%2\"", entry.name, value)};
}

}  // namespace

std::expected<std::string, std::string> check_variable_value(const cmake::CacheEntry& entry,
                                                             const std::string& value) {
    auto checked = normalized_value(entry, value);
    if (checked && *checked == entry.value) {
        return std::unexpected{QCoreApplication::translate("VariableCheck", "No change").toStdString()};
    }
    return checked;
}

}  // namespace agentic_cmake::tool
