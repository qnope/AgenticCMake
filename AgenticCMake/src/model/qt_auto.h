#pragma once

#include "model/fwd_decls.h"
#include "model/target_settings.h"

namespace agentic_cmake::model {

// One of the three Qt switches of CMake: AUTOMOC, AUTOUIC, AUTORCC.
enum class QtAuto {
    Moc,
    Uic,
    Rcc,
};

// Where the value of a target switch comes from.
enum class AutoOrigin {
    Inherited,  // from CMAKE_AUTO* when the target was created (OFF when it was not set)
    Written,    // written on the target with set_target_properties or set_property
};

// The state of one switch of a target: its value, its origin, and the call that writes it (none when inherited).
struct TargetAutoSwitch {
    bool on = false;
    AutoOrigin origin = AutoOrigin::Inherited;
    DeclaringCall call{};

    friend bool operator==(const TargetAutoSwitch&, const TargetAutoSwitch&) = default;
};

// Returns the switch of `which` of `switches`, a TargetQtAuto or a ProjectQtAuto.
template <class Switches>
auto& auto_switch(Switches& switches, QtAuto which) {
    switch (which) {
        case QtAuto::Uic: return switches.uic;
        case QtAuto::Rcc: return switches.rcc;
        case QtAuto::Moc: break;
    }
    return switches.moc;
}

// The AUTOMOC, AUTOUIC and AUTORCC states of a target.
struct TargetQtAuto {
    TargetAutoSwitch moc{};
    TargetAutoSwitch uic{};
    TargetAutoSwitch rcc{};

    [[nodiscard]] const TargetAutoSwitch& at(QtAuto which) const { return auto_switch(*this, which); }
    [[nodiscard]] TargetAutoSwitch& at(QtAuto which) { return auto_switch(*this, which); }

    friend bool operator==(const TargetQtAuto&, const TargetQtAuto&) = default;
};

// The call of the top-level CMakeLists.txt that turns a project switch ON; None when the switch is OFF.
enum class ProjectAutoSource {
    None,
    Set,                   // set(CMAKE_AUTO* ON)
    StandardProjectSetup,  // qt_standard_project_setup()
};

// The state of one switch of the project.
struct ProjectAutoSwitch {
    bool on = false;
    ProjectAutoSource source = ProjectAutoSource::None;

    friend bool operator==(const ProjectAutoSwitch&, const ProjectAutoSwitch&) = default;
};

// The AUTOMOC, AUTOUIC and AUTORCC switches of the project: when one is ON, it takes over the targets' switch.
struct ProjectQtAuto {
    ProjectAutoSwitch moc{};
    ProjectAutoSwitch uic{};
    ProjectAutoSwitch rcc{};

    [[nodiscard]] const ProjectAutoSwitch& at(QtAuto which) const { return auto_switch(*this, which); }
    [[nodiscard]] ProjectAutoSwitch& at(QtAuto which) { return auto_switch(*this, which); }

    friend bool operator==(const ProjectQtAuto&, const ProjectQtAuto&) = default;
};

}  // namespace agentic_cmake::model
