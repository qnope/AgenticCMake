#include "model/qt_switch_state.h"

#include <QCoreApplication>
#include <array>

#include "model/project.h"
#include "model/target_settings.h"

namespace agentic_cmake::model {

namespace {

// Every text of the switches is translated in the context "QtSwitchState"; its literals are marked
// with QT_TRANSLATE_NOOP so that lupdate files them there too.
constexpr const char* Context = "QtSwitchState";

QString translated_text(const char* text) { return QCoreApplication::translate(Context, text); }

std::string translated(const char* text) { return translated_text(text).toStdString(); }

constexpr std::array<QtAuto, 3> Switches{QtAuto::Moc, QtAuto::Uic, QtAuto::Rcc};

const char* name_of(QtAuto which) {
    switch (which) {
    case QtAuto::Uic: return "AUTOUIC";
    case QtAuto::Rcc: return "AUTORCC";
    case QtAuto::Moc: break;
    }
    return "AUTOMOC";
}

std::string project_label(QtAuto which) {
    //: %1 is AUTOMOC, AUTOUIC or AUTORCC, turned ON for the whole project
    return translated_text(QT_TRANSLATE_NOOP("QtSwitchState", "%1 (project)"))
        .arg(QString::fromLatin1(name_of(which)))
        .toStdString();
}

std::string lock_reason(CallLock lock) {
    switch (lock) {
    case CallLock::Written:
        return translated(
            QT_TRANSLATE_NOOP("QtSwitchState", "Written with a variable, a generator expression or a file set"));
    case CallLock::Block:
        return translated(QT_TRANSLATE_NOOP("QtSwitchState", "Written under a condition or in a function"));
    case CallLock::OtherFile:
        return translated(QT_TRANSLATE_NOOP("QtSwitchState", "Written in another file"));
    case CallLock::None:
        break;
    }
    return {};
}

QtSwitchState target_switch(const ProjectAutoSwitch& project, const TargetAutoSwitch& target, QtAuto which,
                            bool read_only) {
    if (project.on) {
        return {.checked = true, .enabled = false, .label = project_label(which)};
    }
    const auto lock = target.origin == AutoOrigin::Written ? target.call.lock : CallLock::None;
    return {.checked = target.on,
            .enabled = !read_only && lock == CallLock::None,
            .label = name_of(which),
            .tooltip = lock_reason(lock)};
}

}  // namespace

QtSwitchStates target_qt_switches(const Project& project, const Target& target, bool read_only) {
    QtSwitchStates states;
    for (const auto which : Switches) {
        states.at(which) = target_switch(project.qt_auto().at(which), target.qt_auto.at(which), which, read_only);
    }
    return states;
}

QtSwitchStates project_qt_switches(const ProjectQtAuto& project, bool read_only) {
    QtSwitchStates states;
    for (const auto which : Switches) {
        states.at(which) = {.checked = project.at(which).on, .enabled = !read_only, .label = name_of(which)};
    }
    return states;
}

}  // namespace agentic_cmake::model
