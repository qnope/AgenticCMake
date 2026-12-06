#include <gtest/gtest.h>

#include "model/project.h"
#include "model/qt_auto.h"
#include "model/qt_switch_state.h"
#include "model/target_settings.h"

using namespace agentic_cmake::model;

namespace {

Target app_target(TargetQtAuto qt_auto = {}) {
    Target target{.name = "app", .type = TargetType::Executable};
    target.qt_auto = qt_auto;
    return target;
}

Project project_with(const Target& target, ProjectQtAuto qt_auto = {}) {
    return Project{{Directory{}}, {target}, {}, {}, qt_auto};
}

TargetAutoSwitch written(bool on, CallLock lock = CallLock::None) {
    return {.on = on, .origin = AutoOrigin::Written, .call = {.file = "CMakeLists.txt", .line = 3, .lock = lock}};
}

ProjectQtAuto project_moc_on() {
    ProjectQtAuto qt_auto;
    qt_auto.moc = {.on = true, .source = ProjectAutoSource::Set};
    return qt_auto;
}

}  // namespace

TEST(QtSwitchState, ProjectAutomocOnMakesTheTargetAutomocCheckedDisabledLabelledProject) {
    const auto target = app_target();
    const auto states = target_qt_switches(project_with(target, project_moc_on()), target, false);

    const auto& moc = states.at(QtAuto::Moc);
    EXPECT_TRUE(moc.checked);
    EXPECT_FALSE(moc.enabled);
    EXPECT_EQ(moc.label, "AUTOMOC (project)");
    const auto& uic = states.at(QtAuto::Uic);
    EXPECT_FALSE(uic.checked);
    EXPECT_TRUE(uic.enabled);
    EXPECT_EQ(uic.label, "AUTOUIC");
}

TEST(QtSwitchState, TargetAutouicWrittenOnInAnUnlockedCallIsCheckedEnabled) {
    TargetQtAuto qt_auto;
    qt_auto.uic = written(true);
    const auto target = app_target(qt_auto);
    const auto states = target_qt_switches(project_with(target), target, false);

    const auto& uic = states.at(QtAuto::Uic);
    EXPECT_TRUE(uic.checked);
    EXPECT_TRUE(uic.enabled);
    EXPECT_EQ(uic.label, "AUTOUIC");
    EXPECT_EQ(uic.tooltip, "");
}

TEST(QtSwitchState, InheritedOffSwitchIsUncheckedEnabled) {
    const auto target = app_target();
    const auto states = target_qt_switches(project_with(target), target, false);

    const auto& rcc = states.at(QtAuto::Rcc);
    EXPECT_FALSE(rcc.checked);
    EXPECT_TRUE(rcc.enabled);
    EXPECT_EQ(rcc.label, "AUTORCC");
    EXPECT_EQ(states.at(QtAuto::Moc).label, "AUTOMOC");
}

TEST(QtSwitchState, InheritedOnSwitchIsChecked) {
    TargetQtAuto qt_auto;
    qt_auto.moc = {.on = true};
    const auto target = app_target(qt_auto);
    const auto states = target_qt_switches(project_with(target), target, false);

    EXPECT_TRUE(states.at(QtAuto::Moc).checked);
    EXPECT_TRUE(states.at(QtAuto::Moc).enabled);
}

TEST(QtSwitchState, TargetAutorccWrittenInABlockIsDisabledWithTheLockReason) {
    TargetQtAuto qt_auto;
    qt_auto.rcc = written(true, CallLock::Block);
    const auto target = app_target(qt_auto);
    const auto states = target_qt_switches(project_with(target), target, false);

    const auto& rcc = states.at(QtAuto::Rcc);
    EXPECT_TRUE(rcc.checked);
    EXPECT_FALSE(rcc.enabled);
    EXPECT_EQ(rcc.label, "AUTORCC");
    EXPECT_EQ(rcc.tooltip, "Written under a condition or in a function");
}

TEST(QtSwitchState, EachLockGivesItsOwnReason) {
    TargetQtAuto qt_auto;
    qt_auto.moc = written(false, CallLock::Written);
    qt_auto.uic = written(false, CallLock::OtherFile);
    const auto target = app_target(qt_auto);
    const auto states = target_qt_switches(project_with(target), target, false);

    EXPECT_FALSE(states.at(QtAuto::Moc).enabled);
    EXPECT_EQ(states.at(QtAuto::Moc).tooltip, "Written with a variable, a generator expression or a file set");
    EXPECT_FALSE(states.at(QtAuto::Uic).enabled);
    EXPECT_EQ(states.at(QtAuto::Uic).tooltip, "Written in another file");
}

TEST(QtSwitchState, ReadOnlyDisablesEveryTargetSwitch) {
    TargetQtAuto qt_auto;
    qt_auto.uic = written(true);
    const auto target = app_target(qt_auto);
    const auto states = target_qt_switches(project_with(target), target, true);

    EXPECT_FALSE(states.at(QtAuto::Moc).enabled);
    EXPECT_FALSE(states.at(QtAuto::Uic).enabled);
    EXPECT_FALSE(states.at(QtAuto::Rcc).enabled);
    EXPECT_TRUE(states.at(QtAuto::Uic).checked);
    EXPECT_EQ(states.at(QtAuto::Uic).label, "AUTOUIC");
}

TEST(QtSwitchState, ProjectSwitchesAreCheckedWhenOnAndEnabled) {
    const auto states = project_qt_switches(project_moc_on(), false);

    EXPECT_TRUE(states.at(QtAuto::Moc).checked);
    EXPECT_TRUE(states.at(QtAuto::Moc).enabled);
    EXPECT_EQ(states.at(QtAuto::Moc).label, "AUTOMOC");
    EXPECT_FALSE(states.at(QtAuto::Uic).checked);
    EXPECT_TRUE(states.at(QtAuto::Uic).enabled);
    EXPECT_EQ(states.at(QtAuto::Uic).label, "AUTOUIC");
    EXPECT_FALSE(states.at(QtAuto::Rcc).checked);
    EXPECT_EQ(states.at(QtAuto::Rcc).label, "AUTORCC");
}

TEST(QtSwitchState, ReadOnlyDisablesEveryProjectSwitch) {
    const auto states = project_qt_switches(project_moc_on(), true);

    EXPECT_TRUE(states.at(QtAuto::Moc).checked);
    EXPECT_FALSE(states.at(QtAuto::Moc).enabled);
    EXPECT_FALSE(states.at(QtAuto::Uic).enabled);
    EXPECT_FALSE(states.at(QtAuto::Rcc).enabled);
}
