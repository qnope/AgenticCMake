#include <gtest/gtest.h>

#include <QStyle>
#include <QStyleFactory>
#include <QStyleOptionComboBox>

#include <memory>

#include "gui/variable_delegate.h"
#include "gui/visibility_delegate.h"
#include "model/command_stack.h"
#include "model/edit_commands.h"
#include "model/project.h"
#include "model/project_edits.h"
#include "model/target_details_model.h"

using namespace agentic_cmake;
using gui::EditorKind;
using model::CallLock;
using model::SettingValue;
using model::Target;
using model::TargetDetailsModel;
using model::Visibility;

namespace {

// app links core (unlocked) and ${LIBS} (locked).
model::PendingProject sample_pending() {
    Target app{.name = "app", .type = model::TargetType::Executable, .editable = true};
    app.declared.links = {SettingValue{.value = "core", .visibility = Visibility::Private},
                          SettingValue{.value = "${LIBS}",
                                       .visibility = Visibility::Private,
                                       .call = {.file = "CMakeLists.txt", .lock = CallLock::Written}}};
    return {.project = model::Project{{model::Directory{.source_path = ".", .targets = {"app"}}}, {app}}};
}

}  // namespace

TEST(VisibilityDelegate, ValueCellIsATextVisibilityCellAChoiceAndALockedValueHasNoEditor) {
    model::CommandStack stack;
    model::EditSession session{stack, sample_pending()};
    const TargetDetailsModel details{session, "app"};
    const auto links = details.index(0, 0, details.index(0, 0));

    EXPECT_EQ(gui::details_editor_kind(details.index(0, TargetDetailsModel::ValueColumn, links)), EditorKind::Text);
    EXPECT_EQ(gui::details_editor_kind(details.index(0, TargetDetailsModel::VisibilityColumn, links)),
              EditorKind::Choices);
    EXPECT_EQ(gui::details_editor_kind(details.index(1, TargetDetailsModel::ValueColumn, links)), EditorKind::None);
    EXPECT_EQ(gui::details_editor_kind(details.index(1, TargetDetailsModel::VisibilityColumn, links)),
              EditorKind::None);
    EXPECT_EQ(gui::details_editor_kind(links), EditorKind::None);
}

TEST(VisibilityDelegate, ReadOnlyDetailsHaveNoEditor) {
    model::CommandStack stack;
    model::EditSession session{stack, sample_pending()};
    TargetDetailsModel details{session, "app"};
    details.set_read_only(true);
    const auto links = details.index(0, 0, details.index(0, 0));

    EXPECT_EQ(gui::details_editor_kind(details.index(0, TargetDetailsModel::ValueColumn, links)), EditorKind::None);
    EXPECT_EQ(gui::details_editor_kind(details.index(0, TargetDetailsModel::VisibilityColumn, links)),
              EditorKind::None);
}

namespace {

// A font where each character is 10 pixels wide and a line 12 pixels high: tests run without fonts.
const gui::TextMetrics Metrics{.width = [](const QString& text) { return 10 * static_cast<int>(text.size()); },
                               .height = 12};

// The size of a combo box whose current text is the given one, as the style computes it.
QSize combo_size(const QStyle& style, const QString& text) {
    const QStyleOptionComboBox combo;
    return style.sizeFromContents(QStyle::CT_ComboBox, &combo, QSize{Metrics.width(text), Metrics.height}, nullptr);
}

}  // namespace

TEST(VisibilityDelegate, EditableVisibilityCellIsWideEnoughForAComboBoxOfTheLongestKeyword) {
    model::CommandStack stack;
    model::EditSession session{stack, sample_pending()};
    const TargetDetailsModel details{session, "app"};
    const auto links = details.index(0, 0, details.index(0, 0));
    const std::unique_ptr<QStyle> style{QStyleFactory::create("Fusion")};
    const QSize cell{10, 10};

    const auto hint =
        gui::details_size_hint(cell, *style, Metrics, details.index(0, TargetDetailsModel::VisibilityColumn, links));

    EXPECT_GE(hint.width(), combo_size(*style, "INTERFACE").width());
    EXPECT_GE(hint.height(), cell.height());
}

TEST(VisibilityDelegate, ValueCellAndLockedVisibilityCellKeepTheirSize) {
    model::CommandStack stack;
    model::EditSession session{stack, sample_pending()};
    const TargetDetailsModel details{session, "app"};
    const auto links = details.index(0, 0, details.index(0, 0));
    const std::unique_ptr<QStyle> style{QStyleFactory::create("Fusion")};
    const QSize cell{10, 10};

    EXPECT_EQ(gui::details_size_hint(cell, *style, Metrics, details.index(0, TargetDetailsModel::ValueColumn, links)),
              cell);
    EXPECT_EQ(
        gui::details_size_hint(cell, *style, Metrics, details.index(1, TargetDetailsModel::VisibilityColumn, links)),
        cell);
}
