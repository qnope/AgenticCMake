#include <string>
#include <vector>

#include <gtest/gtest.h>

#include <QtGlobal>

#include "cmake/cmake_cache.h"
#include "tool/variable_check.h"

using agentic_cmake::cmake::CacheEntry;
using agentic_cmake::tool::check_variable_value;

namespace {

const CacheEntry BoolEntry{.name = "OPT", .type = "BOOL", .value = "OFF"};
const CacheEntry InternalEntry{.name = "CACHE_INT", .type = "INTERNAL", .value = "x"};
const CacheEntry StringEntry{.name = "NAME", .type = "STRING", .value = "a"};

std::vector<std::string> captured_warnings;

void capture_warning(QtMsgType type, const QMessageLogContext&, const QString& message) {
    if (type != QtDebugMsg && type != QtInfoMsg) {
        captured_warnings.push_back(message.toStdString());
    }
}

// The Qt warnings printed while `action` runs.
template <typename Action>
std::vector<std::string> warnings_of(Action action) {
    captured_warnings.clear();
    const auto previous = qInstallMessageHandler(capture_warning);
    action();
    qInstallMessageHandler(previous);
    return captured_warnings;
}

}  // namespace

TEST(VariableCheck, BoolAcceptsTrueFalseOneZeroInAnyCaseAndWritesOnOff) {
    const CacheEntry on_entry{.name = "OPT", .type = "BOOL", .value = "ON"};

    EXPECT_EQ(check_variable_value(BoolEntry, "true"), "ON");
    EXPECT_EQ(check_variable_value(on_entry, "0"), "OFF");
    EXPECT_EQ(check_variable_value(BoolEntry, "On"), "ON");
    EXPECT_EQ(check_variable_value(on_entry, "FALSE"), "OFF");
    EXPECT_EQ(check_variable_value(BoolEntry, "1"), "ON");
    EXPECT_EQ(check_variable_value(on_entry, "off"), "OFF");
}

TEST(VariableCheck, BoolRefusesAnotherValueWithAMessage) {
    const auto checked = check_variable_value(BoolEntry, "maybe");

    ASSERT_FALSE(checked.has_value());
    EXPECT_NE(checked.error().find("maybe"), std::string::npos) << checked.error();
    EXPECT_NE(checked.error().find("OPT"), std::string::npos) << checked.error();
}

TEST(VariableCheck, InternalEntryIsRefusedWithAMessage) {
    const auto checked = check_variable_value(InternalEntry, "y");

    ASSERT_FALSE(checked.has_value());
    EXPECT_NE(checked.error().find("CACHE_INT"), std::string::npos) << checked.error();
}

TEST(VariableCheck, StringGivesTheTextUnchanged) {
    EXPECT_EQ(check_variable_value(StringEntry, "Some text; with ON"), "Some text; with ON");
    EXPECT_EQ(check_variable_value(StringEntry, ""), "");
}

TEST(VariableCheck, TheValueTheEntryAlreadyHasIsRefusedWithNoChange) {
    const CacheEntry on_entry{.name = "OPT", .type = "BOOL", .value = "ON"};

    EXPECT_EQ(check_variable_value(StringEntry, "a"), std::unexpected{std::string{"No change"}});
    EXPECT_EQ(check_variable_value(on_entry, "on"), std::unexpected{std::string{"No change"}});
    EXPECT_EQ(check_variable_value(BoolEntry, "0"), std::unexpected{std::string{"No change"}});
}

TEST(VariableCheck, TheRefusalsPrintNoQtWarning) {
    const auto warnings = warnings_of([] {
        EXPECT_FALSE(check_variable_value(InternalEntry, "y").has_value());
        EXPECT_FALSE(check_variable_value(BoolEntry, "maybe").has_value());
        EXPECT_FALSE(check_variable_value(StringEntry, "a").has_value());
    });

    EXPECT_TRUE(warnings.empty()) << warnings.front();
}
