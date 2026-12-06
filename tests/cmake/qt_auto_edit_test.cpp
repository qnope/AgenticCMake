#include <gtest/gtest.h>

#include <string>

#include "cmake/qt_auto_edit.h"

using namespace agentic_cmake::cmake;

namespace {

const std::string Header = "cmake_minimum_required(VERSION 4.5)\n"
                           "project(demo LANGUAGES CXX)\n";

}  // namespace

TEST(QtAutoEdit, SetPropertyWithNoPropertyCallWritesACallAfterTheAddCall) {
    const std::string text = "add_executable(app main.cpp)\n"
                             "\n"
                             "add_library(core STATIC)\n";

    EXPECT_EQ(set_target_property(text, "app", "AUTOMOC", "ON"), "add_executable(app main.cpp)\n"
                                                                 "set_target_properties(app PROPERTIES AUTOMOC ON)\n"
                                                                 "\n"
                                                                 "add_library(core STATIC)\n");
}

TEST(QtAutoEdit, SetPropertyWritesTheNewCallAfterTheTargetCallsThatFollowTheAddCall) {
    const std::string text = "add_executable(app)\n"
                             "target_sources(app PRIVATE\n"
                             "    main.cpp)\n"
                             "target_link_libraries(app PRIVATE core)\n"
                             "message(STATUS done)\n";

    EXPECT_EQ(set_target_property(text, "app", "AUTOUIC", "ON"), "add_executable(app)\n"
                                                                 "target_sources(app PRIVATE\n"
                                                                 "    main.cpp)\n"
                                                                 "target_link_libraries(app PRIVATE core)\n"
                                                                 "set_target_properties(app PROPERTIES AUTOUIC ON)\n"
                                                                 "message(STATUS done)\n");
}

TEST(QtAutoEdit, SetPropertyAddsThePairToAnUnlockedCallOfTheTarget) {
    const std::string text = "add_executable(app)\n"
                             "set_target_properties(app PROPERTIES OUTPUT_NAME x)\n";

    EXPECT_EQ(set_target_property(text, "app", "AUTOMOC", "ON"),
              "add_executable(app)\n"
              "set_target_properties(app PROPERTIES OUTPUT_NAME x AUTOMOC ON)\n");
}

TEST(QtAutoEdit, SetPropertyAddsThePairToAMultiLineCallOnALineOfItsOwn) {
    const std::string text = "add_executable(app)\n"
                             "set_target_properties(app PROPERTIES\n"
                             "    OUTPUT_NAME \"my app\"\n"
                             ")\n";

    EXPECT_EQ(set_target_property(text, "app", "AUTORCC", "ON"), "add_executable(app)\n"
                                                                 "set_target_properties(app PROPERTIES\n"
                                                                 "    OUTPUT_NAME \"my app\"\n"
                                                                 "    AUTORCC ON)\n");
}

TEST(QtAutoEdit, SetPropertyChangesTheValueOfThePairInPlace) {
    const std::string text = "add_executable(app)\n"
                             "set_target_properties(app PROPERTIES AUTOMOC OFF OUTPUT_NAME x)\n";

    EXPECT_EQ(set_target_property(text, "app", "AUTOMOC", "ON"),
              "add_executable(app)\n"
              "set_target_properties(app PROPERTIES AUTOMOC ON OUTPUT_NAME x)\n");
}

TEST(QtAutoEdit, SetPropertyLeavesLockedCallsAndCallsOfOtherTargetsAndWritesANewCall) {
    const std::string text = "add_executable(app)\n"
                             "set_target_properties(app PROPERTIES OUTPUT_NAME ${NAME})\n"
                             "set_target_properties(core PROPERTIES OUTPUT_NAME x)\n"
                             "if(WIN32)\n"
                             "  set_target_properties(app PROPERTIES WIN32_EXECUTABLE ON)\n"
                             "endif()\n";

    EXPECT_EQ(set_target_property(text, "app", "AUTOMOC", "ON"),
              "add_executable(app)\n"
              "set_target_properties(app PROPERTIES AUTOMOC ON)\n"
              "set_target_properties(app PROPERTIES OUTPUT_NAME ${NAME})\n"
              "set_target_properties(core PROPERTIES OUTPUT_NAME x)\n"
              "if(WIN32)\n"
              "  set_target_properties(app PROPERTIES WIN32_EXECUTABLE ON)\n"
              "endif()\n");
}

TEST(QtAutoEdit, SetPropertyReplacesASetPropertyCallOfTheSameProperty) {
    const std::string text = "add_executable(app)\n"
                             "set_property(TARGET app PROPERTY AUTOMOC OFF)\n";

    EXPECT_EQ(set_target_property(text, "app", "AUTOMOC", "ON"), "add_executable(app)\n"
                                                                 "set_target_properties(app PROPERTIES AUTOMOC ON)\n");
}

TEST(QtAutoEdit, SetPropertyWithNoAddCallAppendsTheCall) {
    EXPECT_EQ(set_target_property(Header, "app", "AUTOMOC", "ON"),
              Header + "\nset_target_properties(app PROPERTIES AUTOMOC ON)\n");
}

TEST(QtAutoEdit, RemovePropertyRemovesThePairAndKeepsTheOtherProperties) {
    const std::string text = "add_executable(app)\n"
                             "set_target_properties(app PROPERTIES OUTPUT_NAME x AUTOMOC ON WIN32_EXECUTABLE ON)\n";

    EXPECT_EQ(remove_target_property(text, "app", "AUTOMOC"),
              "add_executable(app)\n"
              "set_target_properties(app PROPERTIES OUTPUT_NAME x WIN32_EXECUTABLE ON)\n");
}

TEST(QtAutoEdit, RemovePropertyRemovesACallLeftWithNoProperty) {
    const std::string text = "add_executable(app)\n"
                             "set_target_properties(app\n"
                             "    PROPERTIES AUTOMOC ON)\n"
                             "target_sources(app PRIVATE main.cpp)\n";

    EXPECT_EQ(remove_target_property(text, "app", "AUTOMOC"), "add_executable(app)\n"
                                                              "target_sources(app PRIVATE main.cpp)\n");
}

TEST(QtAutoEdit, RemovePropertyRemovesTheSetPropertyCallsOfTheTargetAndProperty) {
    const std::string text = "add_executable(app)\n"
                             "set_property(TARGET app PROPERTY AUTOUIC ON)\n"
                             "set_property(TARGET app PROPERTY OUTPUT_NAME x)\n"
                             "set_property(TARGET core PROPERTY AUTOUIC ON)\n";

    EXPECT_EQ(remove_target_property(text, "app", "AUTOUIC"), "add_executable(app)\n"
                                                              "set_property(TARGET app PROPERTY OUTPUT_NAME x)\n"
                                                              "set_property(TARGET core PROPERTY AUTOUIC ON)\n");
}

TEST(QtAutoEdit, RemovePropertyTakesTheTargetOutOfASetPropertyCallOfSeveralTargets) {
    const std::string text = "set_property(TARGET app core PROPERTY AUTOUIC ON)\n";

    EXPECT_EQ(remove_target_property(text, "app", "AUTOUIC"), "set_property(TARGET core PROPERTY AUTOUIC ON)\n");
}

TEST(QtAutoEdit, RemovePropertyLeavesTheCallsOfOtherTargetsAndLockedCalls) {
    const std::string text = "set_target_properties(core PROPERTIES AUTOMOC ON)\n"
                             "if(WIN32)\n"
                             "  set_target_properties(app PROPERTIES AUTOMOC ON)\n"
                             "endif()\n";

    EXPECT_EQ(remove_target_property(text, "app", "AUTOMOC"), text);
}

TEST(QtAutoEdit, SetVariableOnWritesTheSetAfterTheProjectCall) {
    const std::string text = Header + "\nadd_executable(app)\n";

    EXPECT_EQ(set_variable_on(text, "CMAKE_AUTOMOC"), "cmake_minimum_required(VERSION 4.5)\n"
                                                      "project(demo LANGUAGES CXX)\n"
                                                      "set(CMAKE_AUTOMOC ON)\n"
                                                      "\n"
                                                      "add_executable(app)\n");
}

TEST(QtAutoEdit, SetVariableOnWithNoProjectCallWritesTheSetAtTheTop) {
    EXPECT_EQ(set_variable_on("add_executable(app)\n", "CMAKE_AUTOUIC"), "set(CMAKE_AUTOUIC ON)\n"
                                                                        "add_executable(app)\n");
}

TEST(QtAutoEdit, RemoveVariableRemovesItsUnconditionalSetCalls) {
    const std::string text = Header + "set(CMAKE_AUTOUIC ON)\n"
                                      "set(CMAKE_AUTOMOC ON)\n"
                                      "if(X)\n"
                                      "  set(CMAKE_AUTOUIC ON)\n"
                                      "endif()\n";

    EXPECT_EQ(remove_variable(text, "CMAKE_AUTOUIC"), Header + "set(CMAKE_AUTOMOC ON)\n"
                                                               "if(X)\n"
                                                               "  set(CMAKE_AUTOUIC ON)\n"
                                                               "endif()\n");
}
