#include "gui/qt_switches_panel.h"

#include <utility>

#include <QCheckBox>

#include "model/qt_switch_state.h"

namespace agentic_cmake::gui {

namespace {

constexpr std::array<model::QtAuto, 3> Switches{model::QtAuto::Moc, model::QtAuto::Uic, model::QtAuto::Rcc};

}  // namespace

std::array<QtSwitchRow, 3> qt_switch_rows(const model::QtSwitchStates& states) {
    std::array<QtSwitchRow, 3> rows{};
    for (std::size_t row = 0; row < Switches.size(); ++row) {
        const auto& state = states.at(Switches[row]);
        rows[row] = {.which = Switches[row],
                     .checked = state.checked,
                     .enabled = state.enabled,
                     .label = QString::fromStdString(state.label),
                     .tooltip = QString::fromStdString(state.tooltip)};
    }
    return rows;
}

std::expected<void, std::string> click_qt_switch(const QtSwitchRow& row, bool on, const QtSwitchChange& change) {
    if (!row.enabled || !change) {
        return {};
    }
    return change(row.which, on);
}

QtSwitchesPanel::QtSwitchesPanel(QWidget* parent) : QWidget(parent) {
    ui_.setupUi(this);
    const auto check_boxes = boxes();
    for (std::size_t row = 0; row < check_boxes.size(); ++row) {
        connect(check_boxes[row], &QCheckBox::clicked, this, [this, row](bool on) { clicked(row, on); });
    }
}

void QtSwitchesPanel::show_states(const model::QtSwitchStates& states) {
    rows_ = qt_switch_rows(states);
    const auto check_boxes = boxes();
    for (std::size_t row = 0; row < check_boxes.size(); ++row) {
        check_boxes[row]->setChecked(rows_[row].checked);
        check_boxes[row]->setEnabled(rows_[row].enabled);
        check_boxes[row]->setText(rows_[row].label);
        check_boxes[row]->setToolTip(rows_[row].tooltip);
    }
}

void QtSwitchesPanel::on_change(QtSwitchChange change, Refused refused) {
    change_ = std::move(change);
    refused_ = std::move(refused);
}

std::array<QCheckBox*, 3> QtSwitchesPanel::boxes() const { return {ui_.moc, ui_.uic, ui_.rcc}; }

// A refused change leaves the box as the switch is.
void QtSwitchesPanel::clicked(std::size_t row, bool on) {
    const auto done = click_qt_switch(rows_[row], on, change_);
    if (!done) {
        boxes()[row]->setChecked(rows_[row].checked);
        if (refused_) {
            refused_(done.error());
        }
    }
}

}  // namespace agentic_cmake::gui
