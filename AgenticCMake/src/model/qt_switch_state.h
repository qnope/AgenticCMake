#pragma once

#include <string>

#include "model/fwd_decls.h"
#include "model/qt_auto.h"

namespace agentic_cmake::model {

// What a widget shows of one AUTOMOC / AUTOUIC / AUTORCC switch; label and tooltip are translated.
struct QtSwitchState {
    bool checked = false;
    bool enabled = true;
    std::string label{};
    std::string tooltip{};  // the reason of the lock of the call that writes it; empty when unlocked

    friend bool operator==(const QtSwitchState&, const QtSwitchState&) = default;
};

// The states of the three switches, of a target or of the project.
struct QtSwitchStates {
    QtSwitchState moc{};
    QtSwitchState uic{};
    QtSwitchState rcc{};

    [[nodiscard]] const QtSwitchState& at(QtAuto which) const { return auto_switch(*this, which); }
    [[nodiscard]] QtSwitchState& at(QtAuto which) { return auto_switch(*this, which); }

    friend bool operator==(const QtSwitchStates&, const QtSwitchStates&) = default;
};

// The switches of `target`: a project switch ON takes over the target's (checked, disabled, labelled
// "AUTOMOC (project)"); a value written in a locked call is disabled with the lock's reason as tooltip;
// in read-only mode every switch is disabled.
[[nodiscard]] QtSwitchStates target_qt_switches(const Project& project, const Target& target, bool read_only);

// The switches of the project: checked when ON, enabled unless read-only.
[[nodiscard]] QtSwitchStates project_qt_switches(const ProjectQtAuto& project, bool read_only);

}  // namespace agentic_cmake::model
