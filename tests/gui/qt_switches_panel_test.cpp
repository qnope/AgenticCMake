#include <expected>
#include <optional>
#include <string>
#include <utility>

#include <gtest/gtest.h>

#include <QString>

#include "gui/qt_switches_panel.h"
#include "model/qt_auto.h"
#include "model/qt_switch_state.h"

using namespace agentic_cmake;
using model::QtAuto;
using model::QtSwitchStates;

namespace {

// AUTOMOC on and editable, AUTOUIC locked in another file, AUTORCC taken over by the project switch.
QtSwitchStates sample_states() {
    return {.moc = {.checked = true, .enabled = true, .label = "AUTOMOC"},
            .uic = {.checked = false, .enabled = false, .label = "AUTOUIC", .tooltip = "Written in another file"},
            .rcc = {.checked = true, .enabled = false, .label = "AUTORCC (project)"}};
}

// A change function that records what it is asked, and gives `result`.
struct RecordedChange {
    std::optional<std::pair<QtAuto, bool>> asked{};
    std::expected<void, std::string> result{};

    gui::QtSwitchChange function() {
        return [this](QtAuto which, bool on) {
            asked = std::pair{which, on};
            return result;
        };
    }
};

}  // namespace

TEST(QtSwitchRows, RowsGiveTheThreeSwitchesInOrder) {
    const auto rows = gui::qt_switch_rows(sample_states());

    EXPECT_EQ(rows[0].which, QtAuto::Moc);
    EXPECT_EQ(rows[1].which, QtAuto::Uic);
    EXPECT_EQ(rows[2].which, QtAuto::Rcc);
}

TEST(QtSwitchRows, RowsGiveTheCheckAndEnabledStates) {
    const auto rows = gui::qt_switch_rows(sample_states());

    EXPECT_TRUE(rows[0].checked);
    EXPECT_TRUE(rows[0].enabled);
    EXPECT_FALSE(rows[1].checked);
    EXPECT_FALSE(rows[1].enabled);
    EXPECT_TRUE(rows[2].checked);
    EXPECT_FALSE(rows[2].enabled);
}

TEST(QtSwitchRows, RowsGiveTheLabelsAndTooltips) {
    const auto rows = gui::qt_switch_rows(sample_states());

    EXPECT_EQ(rows[0].label, QString("AUTOMOC"));
    EXPECT_EQ(rows[0].tooltip, QString());
    EXPECT_EQ(rows[1].label, QString("AUTOUIC"));
    EXPECT_EQ(rows[1].tooltip, QString("Written in another file"));
    EXPECT_EQ(rows[2].label, QString("AUTORCC (project)"));
}

TEST(QtSwitchClick, ClickOnAnEnabledSwitchAsksTheChangeOfThatSwitch) {
    RecordedChange change;
    const auto rows = gui::qt_switch_rows(sample_states());

    EXPECT_TRUE(gui::click_qt_switch(rows[0], false, change.function()).has_value());

    ASSERT_TRUE(change.asked.has_value());
    EXPECT_EQ(change.asked->first, QtAuto::Moc);
    EXPECT_FALSE(change.asked->second);
}

TEST(QtSwitchClick, ClickOnADisabledSwitchAsksNothing) {
    RecordedChange change;
    const auto rows = gui::qt_switch_rows(sample_states());

    EXPECT_TRUE(gui::click_qt_switch(rows[1], true, change.function()).has_value());

    EXPECT_FALSE(change.asked.has_value());
}

TEST(QtSwitchClick, RefusedChangeGivesItsMessage) {
    RecordedChange change{.result = std::unexpected{std::string{"locked"}}};
    const auto rows = gui::qt_switch_rows(sample_states());

    const auto done = gui::click_qt_switch(rows[0], false, change.function());

    ASSERT_FALSE(done.has_value());
    EXPECT_EQ(done.error(), "locked");
}
