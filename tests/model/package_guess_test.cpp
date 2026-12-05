#include <gtest/gtest.h>

#include "model/package_guess.h"

using namespace agentic_cmake::model;

TEST(PackageGuess, PortWithoutDashIsTheFindPackageNameAndItsTarget) {
    const auto guess = guess_package("fmt");
    EXPECT_EQ(guess.find_package_name, "fmt");
    EXPECT_EQ(guess.imported_target, "fmt::fmt");
}

TEST(PackageGuess, DashesOfThePortBecomeUnderscores) {
    const auto guess = guess_package("nlohmann-json");
    EXPECT_EQ(guess.find_package_name, "nlohmann_json");
    EXPECT_EQ(guess.imported_target, "nlohmann_json::nlohmann_json");
}

TEST(PackageGuess, EveryDashOfThePortBecomesAnUnderscore) {
    const auto guess = guess_package("a-b-c");
    EXPECT_EQ(guess.find_package_name, "a_b_c");
    EXPECT_EQ(guess.imported_target, "a_b_c::a_b_c");
}

TEST(PackageGuess, EmptyPortGivesEmptyFields) {
    const auto guess = guess_package("");
    EXPECT_EQ(guess.find_package_name, "");
    EXPECT_EQ(guess.imported_target, "");
}
