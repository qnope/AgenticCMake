#include <gtest/gtest.h>

#include <optional>
#include <string>

#include "gui/option_dialog.h"
#include "model/project.h"
#include "tool/option_edits.h"

using namespace agentic_cmake;
using namespace agentic_cmake::gui;

namespace {

model::DeclaredOption enable_tests() {
    return {.name = "ENABLE_TESTS", .help = "Build the tests", .default_on = true, .file = "CMakeLists.txt",
            .line = 3, .editable = true};
}

model::DeclaredOption locked() {
    return {.name = "LOCKED", .help = "Locked", .file = "CMakeLists.txt", .line = 4, .editable = false};
}

// A project with the editable option ENABLE_TESTS and the option LOCKED that the app cannot edit.
model::PendingProject sample_pending(std::vector<model::DeclaredOption> options) {
    return model::PendingProject{
        .source_folder = "/nonexistent/agentic_cmake_option_dialog_test",
        .project = model::Project{{model::Directory{.source_path = "."}}, {}, {}, {}, {}, std::move(options)},
    };
}

model::PendingProject sample_pending() { return sample_pending({enable_tests(), locked()}); }

model::PendingProject pending_without_options() { return sample_pending({}); }

}  // namespace

// Creation mode

TEST(OptionRequest, FieldsGiveTheRequestWithTheNameAndHelpTrimmed) {
    EXPECT_EQ(option_request({.name = " ENABLE_TESTS ", .help = " Build the tests ", .default_on = false}),
              (cmake::OptionCall{.name = "ENABLE_TESTS", .help = "Build the tests", .default_on = false}));
    EXPECT_TRUE(option_request({.name = "WITH_DOCS", .help = "", .default_on = true}).default_on);
}

TEST(OptionValidation, CreationWithAValidNewNameEnablesOkWithNoError) {
    const auto request = option_request({.name = "ENABLE_TESTS", .help = "Build the tests", .default_on = false});
    const auto state = option_validation(pending_without_options(), request);
    EXPECT_TRUE(state.ok_enabled);
    EXPECT_EQ(state.error, "");
}

TEST(OptionValidation, CreationWithANameStartingWithADigitDisablesOkAndShowsTheErrorOfB16) {
    const auto request = option_request({.name = "9X", .help = "", .default_on = false});
    const auto state = option_validation(pending_without_options(), request);
    EXPECT_FALSE(state.ok_enabled);
    EXPECT_EQ(state.error, tool::create_option(pending_without_options(), request).error());
    EXPECT_NE(state.error, "");
}

TEST(OptionValidation, CreationWithAnEmptyOrInvalidOrDeclaredNameDisablesOk) {
    for (const auto* name : {"", "MY-OPT", "MY OPT", "ENABLE_TESTS", "LOCKED"}) {
        const auto state = option_validation(sample_pending(), option_request({.name = name}));
        EXPECT_FALSE(state.ok_enabled) << name;
        EXPECT_NE(state.error, "") << name;
    }
}

// Edit mode

TEST(OptionFields, EditModeFieldsAreFilledWithTheOption) {
    const auto fields = option_fields(enable_tests());
    EXPECT_EQ(fields.name, "ENABLE_TESTS");
    EXPECT_EQ(fields.help, "Build the tests");
    EXPECT_TRUE(fields.default_on);
}

TEST(OptionValidation, EditModeAcceptsTheOwnNameOfTheOption) {
    const auto request = option_request(option_fields(enable_tests()));
    const auto state = option_validation(sample_pending(), request, "ENABLE_TESTS");
    EXPECT_TRUE(state.ok_enabled);
    EXPECT_EQ(state.error, "");
}

TEST(OptionValidation, EditModeAcceptsANewValidName) {
    auto fields = option_fields(enable_tests());
    fields.name = "WITH_TESTS";
    EXPECT_TRUE(option_validation(sample_pending(), option_request(fields), "ENABLE_TESTS").ok_enabled);
}

TEST(OptionValidation, EditModeRefusesTheNameOfAnotherOptionWithTheErrorOfB17) {
    auto fields = option_fields(enable_tests());
    fields.name = "LOCKED";
    const auto request = option_request(fields);
    const auto state = option_validation(sample_pending(), request, "ENABLE_TESTS");
    EXPECT_FALSE(state.ok_enabled);
    EXPECT_EQ(state.error, tool::edit_option(sample_pending(), "ENABLE_TESTS", request).error());
    EXPECT_NE(state.error, "");
}

TEST(OptionValidation, EditModeRefusesAnInvalidName) {
    auto fields = option_fields(enable_tests());
    fields.name = "9X";
    EXPECT_FALSE(option_validation(sample_pending(), option_request(fields), "ENABLE_TESTS").ok_enabled);
}

TEST(OptionValidation, EditModeRefusesAnOptionThatIsNotEditable) {
    const auto state = option_validation(sample_pending(), option_request(option_fields(locked())), "LOCKED");
    EXPECT_FALSE(state.ok_enabled);
    EXPECT_NE(state.error, "");
}
