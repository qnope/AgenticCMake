#pragma once

#include <array>
#include <expected>
#include <functional>
#include <string>

#include <QString>
#include <QWidget>

#include "gui/fwd_decls.h"
#include "model/fwd_decls.h"
#include "model/qt_auto.h"
#include "model/qt_switch_state.h"
#include "ui_qt_switches.h"

namespace agentic_cmake::gui {

// What a check box of the switches panel shows of one AUTOMOC / AUTOUIC / AUTORCC switch.
struct QtSwitchRow {
    model::QtAuto which = model::QtAuto::Moc;
    bool checked = false;
    bool enabled = false;
    QString label;
    QString tooltip;
};

// Asks the change of a switch to `on`; gives the message of its refusal.
using QtSwitchChange = std::function<std::expected<void, std::string>(model::QtAuto which, bool on)>;

// The rows of the three switches, in the order AUTOMOC, AUTOUIC, AUTORCC.
std::array<QtSwitchRow, 3> qt_switch_rows(const model::QtSwitchStates& states);

// A click that turns the switch of `row` to `on`: asks the change when the row is enabled, nothing otherwise.
std::expected<void, std::string> click_qt_switch(const QtSwitchRow& row, bool on, const QtSwitchChange& change);

// The three AUTO* check boxes of a target or of the project; a click on one asks its change.
class QtSwitchesPanel : public QWidget {
public:
    // Called with the message of a refused change.
    using Refused = std::function<void(const std::string& message)>;

    explicit QtSwitchesPanel(QWidget* parent = nullptr);

    void show_states(const model::QtSwitchStates& states);
    void on_change(QtSwitchChange change, Refused refused);

private:
    [[nodiscard]] std::array<QCheckBox*, 3> boxes() const;
    void clicked(std::size_t row, bool on);

    Ui::QtSwitchesPanel ui_;
    std::array<QtSwitchRow, 3> rows_{};
    QtSwitchChange change_;
    Refused refused_;
};

}  // namespace agentic_cmake::gui
