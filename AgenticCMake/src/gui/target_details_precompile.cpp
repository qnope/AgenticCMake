#include "gui/target_details_panel.h"

#include <QFileDialog>
#include <QItemSelectionModel>
#include <QMenu>

#include "model/target_details_model.h"
#include "tool/project_tools.h"

// The precompiled header edits of the Target panel, which push their own undo texts on the session.
namespace agentic_cmake::gui {

tool::EditSession* TargetDetailsPanel::editable_session() const {
    return tools_ != nullptr && !read_only_ ? tools_->session() : nullptr;
}

// A refused reuse shows its message and pushes nothing.
void TargetDetailsPanel::fill_reuse_menu(QMenu& menu) {
    menu.clear();
    const auto* session = editable_session();
    const auto target = link_ ? link_->target() : std::nullopt;
    if (session == nullptr || !target) {
        return;
    }
    for (const auto& other : reuse_choices(session->pending(), target->name)) {
        menu.addAction(QString::fromStdString(other), this, [this, name = target->name, other] {
            if (auto* current = editable_session()) {
                show_result(push_reuse(*current, name, other));
            }
        });
    }
}

// A typed `<header>` is accepted as typed, a chosen file is relative to the directory of the target.
void TargetDetailsPanel::add_precompile_header() {
    auto* session = editable_session();
    const auto target = link_ ? link_->target() : std::nullopt;
    if (session == nullptr || !target) {
        return;
    }
    const auto chosen = QFileDialog::getSaveFileName(
        this, tr("Add precompiled header"),
        QString::fromStdString(target_folder(session->pending(), target->name).string()), {}, nullptr,
        QFileDialog::DontConfirmOverwrite);
    if (!chosen.isEmpty()) {
        const auto header = precompile_header_value(session->pending(), target->name, chosen.toStdString());
        show_result(push_precompile_header(*session, target->name, header));
    }
}

// The selected "Reuse from" row is removed first, then the selected values.
void TargetDetailsPanel::remove_selected() {
    const auto selected = ui_.tree->selectionModel()->selectedIndexes();
    const auto target = link_->target();
    if (editable_session() != nullptr && target && link_->details() != nullptr) {
        show_result(remove_selected_rows(*tools_, target->name, *link_->details(), selected));
    }
}

}  // namespace agentic_cmake::gui
