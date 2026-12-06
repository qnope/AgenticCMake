#include <gtest/gtest.h>

#include "loader/static_reader.h"
#include "model/project.h"
#include "model/qt_auto.h"
#include "static_reader_test_helpers.h"

namespace agentic_cmake::loader {
namespace {

using model::AutoOrigin;
using model::CallLock;
using model::DeclaringCall;
using model::ProjectAutoSource;
using model::ProjectAutoSwitch;
using model::QtAuto;
using model::TargetAutoSwitch;
using namespace static_reader_test;

const TargetAutoSwitch InheritedOn{.on = true, .origin = AutoOrigin::Inherited};
const TargetAutoSwitch InheritedOff{.on = false, .origin = AutoOrigin::Inherited};

TargetAutoSwitch written(bool on, int line, CallLock lock = CallLock::None) {
    return {.on = on, .origin = AutoOrigin::Written,
            .call = DeclaringCall{.file = "CMakeLists.txt", .line = line, .lock = lock}};
}

model::Project read_root(const std::string& text) {
    return read({{"CMakeLists.txt", text}}).project;
}

TEST(StaticQtAuto, TargetCreatedAfterSetInheritsTheSwitchAndOneCreatedBeforeIsOff) {
    const auto project = read_root("add_executable(before b.cpp)\n"
                                   "set(CMAKE_AUTOMOC ON)\n"
                                   "set(CMAKE_AUTOUIC ON)\n"
                                   "set(CMAKE_AUTORCC ON)\n"
                                   "add_executable(app main.cpp)\n");

    EXPECT_EQ(target(project, "app").qt_auto.at(QtAuto::Moc), InheritedOn);
    EXPECT_EQ(target(project, "app").qt_auto.at(QtAuto::Uic), InheritedOn);
    EXPECT_EQ(target(project, "app").qt_auto.at(QtAuto::Rcc), InheritedOn);
    EXPECT_EQ(target(project, "before").qt_auto, model::TargetQtAuto{});
}

TEST(StaticQtAuto, TargetCreatedAfterSetOffOrUnsetIsOff) {
    const auto project = read_root("set(CMAKE_AUTOMOC ON)\n"
                                   "set(CMAKE_AUTOMOC OFF)\n"
                                   "add_library(off STATIC a.cpp)\n"
                                   "set(CMAKE_AUTOMOC ON)\n"
                                   "unset(CMAKE_AUTOMOC)\n"
                                   "add_library(unset STATIC b.cpp)\n");

    EXPECT_EQ(target(project, "off").qt_auto.at(QtAuto::Moc), InheritedOff);
    EXPECT_EQ(target(project, "unset").qt_auto.at(QtAuto::Moc), InheritedOff);
}

TEST(StaticQtAuto, StandardProjectSetupTurnsMocAndUicOnForLaterTargets) {
    const auto project = read_root("qt_standard_project_setup()\nadd_executable(app main.cpp)\n");
    const auto app = target(project, "app");

    EXPECT_EQ(app.qt_auto.at(QtAuto::Moc), InheritedOn);
    EXPECT_EQ(app.qt_auto.at(QtAuto::Uic), InheritedOn);
    EXPECT_EQ(app.qt_auto.at(QtAuto::Rcc), InheritedOff);
}

TEST(StaticQtAuto, SetTargetPropertiesWritesTheAutoPropertiesWithItsCall) {
    const auto project = read_root("set(CMAKE_AUTOUIC ON)\n"
                                   "add_executable(app main.cpp)\n"
                                   "set_target_properties(app PROPERTIES\n"
                                   "    AUTOMOC ON AUTOUIC OFF OUTPUT_NAME x)\n");
    const auto app = target(project, "app");

    EXPECT_EQ(app.qt_auto.at(QtAuto::Moc), written(true, 3));
    EXPECT_EQ(app.qt_auto.at(QtAuto::Uic), written(false, 3));
    EXPECT_EQ(app.qt_auto.at(QtAuto::Rcc), InheritedOff);
    EXPECT_EQ(app.declared, target(read_root("add_executable(app main.cpp)\n"), "app").declared);
}

TEST(StaticQtAuto, SetPropertyWritesTheAutoProperty) {
    const auto project = read_root("add_executable(app main.cpp)\n"
                                   "set_property(TARGET app PROPERTY AUTORCC ON)\n");

    EXPECT_EQ(target(project, "app").qt_auto.at(QtAuto::Rcc), written(true, 2));
}

TEST(StaticQtAuto, PropertyWrittenInAnIfBodyIsLockedBlock) {
    const auto project = read_root("add_executable(app main.cpp)\n"
                                   "if(TRUE)\n"
                                   "  set_property(TARGET app PROPERTY AUTORCC ON)\n"
                                   "endif()\n");

    EXPECT_EQ(target(project, "app").qt_auto.at(QtAuto::Rcc), written(true, 3, CallLock::Block));
}

TEST(StaticQtAuto, TopLevelSetTurnsTheProjectSwitchOnFromSet) {
    const auto project = read_root("project(demo)\nset(CMAKE_AUTOUIC ON)\n");

    EXPECT_EQ(project.qt_auto().at(QtAuto::Uic), (ProjectAutoSwitch{.on = true, .source = ProjectAutoSource::Set}));
    EXPECT_EQ(project.qt_auto().at(QtAuto::Moc), ProjectAutoSwitch{});
}

TEST(StaticQtAuto, SetInAnIfOrInASubdirectoryLeavesTheProjectSwitchOff) {
    const auto in_if = read_root("project(demo)\nif(TRUE)\n  set(CMAKE_AUTOUIC ON)\nendif()\n");
    const auto in_subdirectory = read({{"CMakeLists.txt", "project(demo)\nadd_subdirectory(sub)\n"},
                                       {"sub/CMakeLists.txt", "set(CMAKE_AUTOUIC ON)\n"}})
                                     .project;

    EXPECT_EQ(in_if.qt_auto().at(QtAuto::Uic), ProjectAutoSwitch{});
    EXPECT_EQ(in_subdirectory.qt_auto().at(QtAuto::Uic), ProjectAutoSwitch{});
}

TEST(StaticQtAuto, TopLevelSetOffLeavesTheProjectSwitchOff) {
    const auto project = read_root("set(CMAKE_AUTOMOC ON)\nset(CMAKE_AUTOMOC OFF)\n");

    EXPECT_EQ(project.qt_auto().at(QtAuto::Moc), ProjectAutoSwitch{});
}

TEST(StaticQtAuto, AcceptanceProjectStandardSetupWithCoreMocOff) {
    const auto project = read({{"CMakeLists.txt",
                                "project(demo)\n"
                                "qt_standard_project_setup()\n"
                                "add_subdirectory(core)\n"},
                               {"core/CMakeLists.txt",
                                "add_library(core STATIC core.cpp)\n"
                                "set_target_properties(core PROPERTIES AUTOMOC OFF)\n"}})
                             .project;
    const ProjectAutoSwitch from_setup{.on = true, .source = ProjectAutoSource::StandardProjectSetup};

    EXPECT_EQ(project.qt_auto().at(QtAuto::Moc), from_setup);
    EXPECT_EQ(project.qt_auto().at(QtAuto::Uic), from_setup);
    EXPECT_EQ(project.qt_auto().at(QtAuto::Rcc), ProjectAutoSwitch{});
    EXPECT_EQ(target(project, "core").qt_auto.at(QtAuto::Moc),
              (TargetAutoSwitch{.on = false, .origin = AutoOrigin::Written,
                                .call = DeclaringCall{.file = "core/CMakeLists.txt", .line = 2}}));
}

}  // namespace
}  // namespace agentic_cmake::loader
