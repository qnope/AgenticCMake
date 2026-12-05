#include <gtest/gtest.h>

#include "cmake/find_package_edit.h"

namespace {

using agentic_cmake::cmake::add_find_package;
using agentic_cmake::cmake::remove_find_package;

}  // namespace

TEST(FindPackageEdit, AddedAfterTheLastUnconditionalFindPackage) {
    const auto text = "cmake_minimum_required(VERSION 4.5)\n"
                      "project(x)\n"
                      "find_package(Qt6 REQUIRED)\n"
                      "find_package(GTest\n"
                      "    CONFIG REQUIRED)\n"
                      "if(WIN32)\n"
                      "    find_package(Win REQUIRED)\n"
                      "endif()\n"
                      "add_subdirectory(src)\n";
    EXPECT_EQ(add_find_package(text, "fmt"), "cmake_minimum_required(VERSION 4.5)\n"
                                              "project(x)\n"
                                              "find_package(Qt6 REQUIRED)\n"
                                              "find_package(GTest\n"
                                              "    CONFIG REQUIRED)\n"
                                              "find_package(fmt CONFIG REQUIRED)\n"
                                              "if(WIN32)\n"
                                              "    find_package(Win REQUIRED)\n"
                                              "endif()\n"
                                              "add_subdirectory(src)\n");
}

TEST(FindPackageEdit, AddedAfterProjectWithoutFindPackage) {
    const auto text = "cmake_minimum_required(VERSION 4.5)\n"
                      "project(x\n"
                      "    LANGUAGES CXX)\n"
                      "add_subdirectory(src)\n";
    EXPECT_EQ(add_find_package(text, "fmt"), "cmake_minimum_required(VERSION 4.5)\n"
                                              "project(x\n"
                                              "    LANGUAGES CXX)\n"
                                              "find_package(fmt CONFIG REQUIRED)\n"
                                              "add_subdirectory(src)\n");
}

TEST(FindPackageEdit, AddedAfterProjectWhenTheOnlyFindPackageIsConditional) {
    const auto text = "project(x)\n"
                      "if(WIN32)\n"
                      "    find_package(Win REQUIRED)\n"
                      "endif()\n";
    EXPECT_EQ(add_find_package(text, "fmt"), "project(x)\n"
                                              "find_package(fmt CONFIG REQUIRED)\n"
                                              "if(WIN32)\n"
                                              "    find_package(Win REQUIRED)\n"
                                              "endif()\n");
}

TEST(FindPackageEdit, AddedAfterALastLineWithoutNewline) {
    EXPECT_EQ(add_find_package("project(x)", "fmt"), "project(x)\nfind_package(fmt CONFIG REQUIRED)\n");
}

TEST(FindPackageEdit, AddedAtTheTopWithoutProject) {
    EXPECT_EQ(add_find_package("add_subdirectory(src)\n", "fmt"),
              "find_package(fmt CONFIG REQUIRED)\nadd_subdirectory(src)\n");
    EXPECT_EQ(add_find_package("", "fmt"), "find_package(fmt CONFIG REQUIRED)\n");
}

TEST(FindPackageEdit, NothingChangesWhenAnUnconditionalFindPackageExists) {
    const auto text = "project(x)\n"
                      "find_package(fmt 10 REQUIRED)\n"
                      "find_package(Qt6 REQUIRED)\n";
    EXPECT_EQ(add_find_package(text, "fmt"), text);
}

TEST(FindPackageEdit, AFindPackageUnderIfDoesNotCount) {
    const auto text = "project(x)\n"
                      "if(USE_FMT)\n"
                      "    find_package(fmt REQUIRED)\n"
                      "endif()\n";
    EXPECT_EQ(add_find_package(text, "fmt"), "project(x)\n"
                                              "find_package(fmt CONFIG REQUIRED)\n"
                                              "if(USE_FMT)\n"
                                              "    find_package(fmt REQUIRED)\n"
                                              "endif()\n");
}

TEST(FindPackageEdit, AFindPackageInAFunctionDoesNotCount) {
    const auto text = "project(x)\n"
                      "function(f)\n"
                      "    find_package(fmt REQUIRED)\n"
                      "endfunction()\n";
    EXPECT_EQ(add_find_package(text, "fmt"), "project(x)\n"
                                              "find_package(fmt CONFIG REQUIRED)\n"
                                              "function(f)\n"
                                              "    find_package(fmt REQUIRED)\n"
                                              "endfunction()\n");
}

TEST(FindPackageEdit, AFindPackageInACommentDoesNotCount) {
    const auto text = "project(x)\n"
                      "# find_package(fmt REQUIRED)\n";
    EXPECT_EQ(add_find_package(text, "fmt"), "project(x)\n"
                                              "find_package(fmt CONFIG REQUIRED)\n"
                                              "# find_package(fmt REQUIRED)\n");
}

TEST(FindPackageEdit, RemovesTheUnconditionalCallsAndKeepsTheOthers) {
    const auto text = "project(x)\n"
                      "find_package(fmt REQUIRED)\n"
                      "find_package(Qt6 REQUIRED)\n"
                      "find_package(fmt\n"
                      "    CONFIG\n"
                      "    REQUIRED)\n"
                      "if(USE_FMT)\n"
                      "    find_package(fmt REQUIRED)\n"
                      "endif()\n"
                      "find_package(fmtlib REQUIRED)\n";
    EXPECT_EQ(remove_find_package(text, "fmt"), "project(x)\n"
                                                 "find_package(Qt6 REQUIRED)\n"
                                                 "if(USE_FMT)\n"
                                                 "    find_package(fmt REQUIRED)\n"
                                                 "endif()\n"
                                                 "find_package(fmtlib REQUIRED)\n");
}

TEST(FindPackageEdit, RemovingAnAbsentPackageChangesNothing) {
    const auto text = "project(x)\nfind_package(Qt6 REQUIRED)\n";
    EXPECT_EQ(remove_find_package(text, "fmt"), text);
}

TEST(FindPackageEdit, AddThenAddAgainThenRemoveGivesBackTheOriginal) {
    const auto text = "project(x)\n"
                      "find_package(Qt6 REQUIRED)\n"
                      "add_subdirectory(src)\n";
    const auto added = add_find_package(text, "fmt");
    EXPECT_EQ(added, "project(x)\n"
                     "find_package(Qt6 REQUIRED)\n"
                     "find_package(fmt CONFIG REQUIRED)\n"
                     "add_subdirectory(src)\n");
    EXPECT_EQ(add_find_package(added, "fmt"), added);
    EXPECT_EQ(remove_find_package(added, "fmt"), text);
}
