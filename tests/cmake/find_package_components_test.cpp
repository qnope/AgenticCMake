#include <gtest/gtest.h>

#include <string>

#include "cmake/find_package_components.h"

namespace {

using agentic_cmake::cmake::add_find_package_components;
using agentic_cmake::cmake::remove_find_package_components;

const std::string Header = "cmake_minimum_required(VERSION 4.5)\n"
                           "project(x)\n";

}  // namespace

TEST(FindPackageComponents, AddedAfterTheExistingComponentsEachOnce) {
    const auto text = Header + "find_package(Qt6 REQUIRED COMPONENTS Core Widgets)\n"
                               "add_subdirectory(src)\n";

    EXPECT_EQ(add_find_package_components(text, "Qt6", {"Widgets", "Network"}),
              Header + "find_package(Qt6 REQUIRED COMPONENTS Core Widgets Network)\n"
                       "add_subdirectory(src)\n");
}

TEST(FindPackageComponents, AllComponentsAlreadyThereLeaveTheText) {
    const auto text = Header + "find_package(Qt6 REQUIRED COMPONENTS Core Widgets)\n";

    EXPECT_EQ(add_find_package_components(text, "Qt6", {"Widgets", "Core"}), text);
}

TEST(FindPackageComponents, ComponentsAreAddedBeforeTheNextKeywordOfTheCall) {
    const auto text = Header + "find_package(Qt6 REQUIRED COMPONENTS Core OPTIONAL_COMPONENTS Svg)\n";

    EXPECT_EQ(add_find_package_components(text, "Qt6", {"Widgets"}),
              Header + "find_package(Qt6 REQUIRED COMPONENTS Core Widgets OPTIONAL_COMPONENTS Svg)\n");
}

TEST(FindPackageComponents, CallWithoutComponentsGetsThem) {
    const auto text = Header + "find_package(Qt6 REQUIRED)\n";

    EXPECT_EQ(add_find_package_components(text, "Qt6", {"Widgets"}),
              Header + "find_package(Qt6 REQUIRED COMPONENTS Widgets)\n");
}

TEST(FindPackageComponents, WithoutCallItIsAddedAfterTheLastUnconditionalFindPackage) {
    const auto text = Header + "find_package(fmt CONFIG REQUIRED)\n"
                               "find_package(GTest\n"
                               "    CONFIG REQUIRED)\n"
                               "add_subdirectory(src)\n";

    EXPECT_EQ(add_find_package_components(text, "Qt6", {"Widgets", "Network"}),
              Header + "find_package(fmt CONFIG REQUIRED)\n"
                       "find_package(GTest\n"
                       "    CONFIG REQUIRED)\n"
                       "find_package(Qt6 REQUIRED COMPONENTS Widgets Network)\n"
                       "add_subdirectory(src)\n");
}

TEST(FindPackageComponents, WithoutFindPackageItIsAddedAfterProject) {
    const auto text = Header + "add_subdirectory(src)\n";

    EXPECT_EQ(add_find_package_components(text, "Qt6", {"Widgets", "Network"}),
              Header + "find_package(Qt6 REQUIRED COMPONENTS Widgets Network)\n"
                       "add_subdirectory(src)\n");
}

TEST(FindPackageComponents, CallInsideIfIsNotUsed) {
    const auto text = Header + "if(WIN32)\n"
                               "    find_package(Qt6 REQUIRED COMPONENTS Core)\n"
                               "endif()\n";

    EXPECT_EQ(add_find_package_components(text, "Qt6", {"Widgets"}),
              Header + "find_package(Qt6 REQUIRED COMPONENTS Widgets)\n"
                       "if(WIN32)\n"
                       "    find_package(Qt6 REQUIRED COMPONENTS Core)\n"
                       "endif()\n");
}

TEST(FindPackageComponents, CallOnSeveralLinesIsWrittenAgainOnOneLine) {
    const auto text = Header + "find_package(Qt6 REQUIRED\n"
                               "    COMPONENTS Core)\n"
                               "add_subdirectory(src)\n";

    EXPECT_EQ(add_find_package_components(text, "Qt6", {"Gui"}),
              Header + "find_package(Qt6 REQUIRED COMPONENTS Core Gui)\n"
                       "add_subdirectory(src)\n");
}

TEST(FindPackageComponents, RemovingAComponentLeavesTheOthers) {
    const auto text = Header + "find_package(Qt6 REQUIRED COMPONENTS Core Widgets Network)\n"
                               "add_subdirectory(src)\n";

    EXPECT_EQ(remove_find_package_components(text, "Qt6", {"Core"}),
              Header + "find_package(Qt6 REQUIRED COMPONENTS Widgets Network)\n"
                       "add_subdirectory(src)\n");
}

TEST(FindPackageComponents, RemovingTheLastComponentRemovesTheLinesOfTheCall) {
    const auto text = Header + "find_package(Qt6 REQUIRED\n"
                               "    COMPONENTS Widgets Network)\n"
                               "add_subdirectory(src)\n";

    EXPECT_EQ(remove_find_package_components(text, "Qt6", {"Network", "Widgets"}),
              Header + "add_subdirectory(src)\n");
}

TEST(FindPackageComponents, RemovingAComponentNotThereLeavesTheText) {
    const auto text = Header + "find_package(Qt6 REQUIRED COMPONENTS Core)\n"
                               "if(WIN32)\n"
                               "    find_package(Qt6 REQUIRED COMPONENTS Widgets)\n"
                               "endif()\n";

    EXPECT_EQ(remove_find_package_components(text, "Qt6", {"Widgets"}), text);
}

TEST(FindPackageComponents, RemovingFromOtherPackageLeavesTheText) {
    const auto text = Header + "find_package(Boost REQUIRED COMPONENTS Core)\n";

    EXPECT_EQ(remove_find_package_components(text, "Qt6", {"Core"}), text);
}
