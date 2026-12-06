#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "loader/static_reader.h"
#include "model/project.h"
#include "model/qt_auto.h"
#include "static_reader_test_helpers.h"

namespace agentic_cmake::loader {
namespace {

using model::AutoOrigin;
using model::QtAuto;
using model::SettingValue;
using model::TargetType;
using model::Visibility;
using namespace static_reader_test;

using Values = std::vector<SettingValue>;

model::Project read_root(const std::string& text) {
    return read({{"CMakeLists.txt", text}}).project;
}

TEST(StaticQtCommands, QtAddExecutableGivesAnExecutableWithoutItsKeywordsAsSources) {
    for (const std::string command : {"qt_add_executable", "qt6_add_executable"}) {
        const auto project = read_root("project(demo)\n" + command + "(app WIN32 MANUAL_FINALIZATION main.cpp)\n");
        const auto app = target(project, "app");

        EXPECT_EQ(app.type, TargetType::Executable) << command;
        EXPECT_EQ(app.declared.sources, (Values{{"main.cpp", Visibility::Private}})) << command;
        EXPECT_EQ(app.definition_file, "CMakeLists.txt") << command;
        EXPECT_EQ(app.definition_line, 2) << command;
    }
}

TEST(StaticQtCommands, QtAddLibraryGivesALibraryOfTheGivenType) {
    const auto project = read_root("qt_add_library(core STATIC a.cpp)\n"
                                   "qt6_add_library(shared SHARED MANUAL_FINALIZATION b.cpp)\n"
                                   "qt_add_library(plain c.cpp)\n"
                                   "add_library(reference d.cpp)\n");

    EXPECT_EQ(target(project, "core").type, TargetType::StaticLibrary);
    EXPECT_EQ(target(project, "core").declared.sources, (Values{{"a.cpp", Visibility::Private}}));
    EXPECT_EQ(target(project, "shared").type, TargetType::SharedLibrary);
    EXPECT_EQ(target(project, "shared").declared.sources, (Values{{"b.cpp", Visibility::Private}}));
    EXPECT_EQ(target(project, "plain").type, target(project, "reference").type);
    EXPECT_EQ(target(project, "plain").declared.sources, (Values{{"c.cpp", Visibility::Private}}));
}

TEST(StaticQtCommands, QtAddExecutableInheritsTheAutoSwitches) {
    const auto project = read_root("set(CMAKE_AUTOMOC ON)\nqt_add_executable(app main.cpp)\n");

    EXPECT_EQ(target(project, "app").qt_auto.at(QtAuto::Moc),
              (model::TargetAutoSwitch{.on = true, .origin = AutoOrigin::Inherited}));
}

TEST(StaticQtCommands, QtAddResourcesOnATargetDeclaresOnlyItsFiles) {
    for (const std::string command : {"qt_add_resources", "qt6_add_resources"}) {
        const auto project = read_root("qt_add_executable(app main.cpp)\n" + command +
                                       "(app \"icons\" PREFIX \"/\" BASE . LANG en BIG_RESOURCES OPTIONS -x\n"
                                       "    OUTPUT_TARGETS out FILES a.png img/b.svg)\n");
        const auto app = target(project, "app");

        EXPECT_EQ(app.declared.resources, (Values{{"a.png"}, {"img/b.svg"}})) << command;
        EXPECT_EQ(app.declared.resources.at(0).call.line, 2) << command;
        EXPECT_EQ(app.declared.sources, (Values{{"main.cpp", Visibility::Private}})) << command;
    }
}

TEST(StaticQtCommands, QtAddResourcesOnAnUnknownTargetAddsNothing) {
    const auto result = read({{"CMakeLists.txt", "add_executable(app main.cpp)\n"
                                                 "qt_add_resources(other \"icons\" FILES a.png)\n"
                                                 "qt_add_resources(app \"icons\" FILES b.png)\n"}});

    EXPECT_FALSE(has_target(result, "other"));
    EXPECT_EQ(target(result.project, "app").declared.resources, (Values{{"b.png"}}));
}

TEST(StaticQtCommands, QtWrapUiSetsTheVariableToItsForms) {
    for (const std::string command : {"qt_wrap_ui", "qt6_wrap_ui", "qt5_wrap_ui"}) {
        const auto project = read_root(command + "(UI_HDRS a.ui b.ui OPTIONS -x)\n"
                                                 "add_executable(app main.cpp ${UI_HDRS})\n");

        EXPECT_EQ(target(project, "app").declared.sources,
                  (Values{{"main.cpp", Visibility::Private}, {"a.ui", Visibility::Private},
                          {"b.ui", Visibility::Private}}))
            << command;
    }
}

TEST(StaticQtCommands, QtAddResourcesSetsTheVariableToItsFiles) {
    for (const std::string command : {"qt_add_resources", "qt6_add_resources", "qt5_add_resources"}) {
        const auto project = read_root(command + "(RCC_SRCS res.qrc)\n"
                                                 "add_executable(app main.cpp)\n"
                                                 "target_sources(app PRIVATE ${RCC_SRCS})\n");
        const auto app = target(project, "app");

        EXPECT_EQ(app.declared.sources, (Values{{"main.cpp", Visibility::Private}, {"res.qrc", Visibility::Private}}))
            << command;
        EXPECT_TRUE(app.declared.resources.empty()) << command;
    }
}

}  // namespace
}  // namespace agentic_cmake::loader
