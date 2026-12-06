#include "gui/prompt_panel.h"

#include <QAbstractItemModel>
#include <QKeyEvent>
#include <QListView>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>

#include "ai/prompt_session.h"
#include "ai/transcript_model.h"
#include "gui/transcript_style.h"

namespace agentic_cmake::gui {

PromptButtons prompt_buttons(bool running, const QString& input) {
    return {.send = !running && !input.trimmed().isEmpty(), .stop = running};
}

bool is_send_key(int key, Qt::KeyboardModifiers modifiers) {
    return (key == Qt::Key_Return || key == Qt::Key_Enter) && (modifiers.testFlag(Qt::ControlModifier) || modifiers.testFlag(Qt::MetaModifier)) &&
           !modifiers.testFlag(Qt::ShiftModifier) && !modifiers.testFlag(Qt::AltModifier);
}

InputAfter send_input(ai::PromptSession& session, const QString& input) {
    if (!prompt_buttons(session.running(), input).send) {
        return InputAfter::Keep;
    }
    return session.send_prompt(input.toStdString()) ? InputAfter::Clear : InputAfter::Keep;
}

InputAfter stop_prompt(ai::PromptSession& session) {
    session.stop();
    return InputAfter::Keep;
}

InputAfter start_new_conversation(ai::PromptSession& session) {
    session.new_conversation();
    return InputAfter::Keep;
}

PromptPanel::PromptPanel(ai::PromptSession& session, QWidget* parent) : QWidget(parent), session_{session} {
    ui_.setupUi(this);
    ui_.transcript->setModel(&session_.transcript_model());
    ui_.transcript->setItemDelegate(new TranscriptDelegate(ui_.transcript));
    connect(&session_.transcript_model(), &QAbstractItemModel::rowsInserted, ui_.transcript,
            &QListView::scrollToBottom);
    ui_.input->installEventFilter(this);
    connect(ui_.input, &QPlainTextEdit::textChanged, this, [this] { update_buttons(); });
    connect(ui_.send, &QPushButton::clicked, this, [this] { apply(send_input(session_, ui_.input->toPlainText())); });
    connect(ui_.stop, &QPushButton::clicked, this, [this] { apply(stop_prompt(session_)); });
    connect(ui_.new_conversation, &QPushButton::clicked, this,
            [this] { apply(start_new_conversation(session_)); });
    // The session keeps its listeners: the guard ignores a change that comes after the panel is gone.
    session_.on_running_changed([panel = QPointer{this}](bool) {
        if (panel) {
            panel->update_buttons();
        }
    });
    update_buttons();
}

bool PromptPanel::eventFilter(QObject* watched, QEvent* event) {
    if (watched == ui_.input && event->type() == QEvent::KeyPress) {
        const auto& key = static_cast<const QKeyEvent&>(*event);
        if (is_send_key(key.key(), key.modifiers())) {
            apply(send_input(session_, ui_.input->toPlainText()));
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void PromptPanel::apply(InputAfter after) {
    if (after == InputAfter::Clear) {
        ui_.input->clear();
    }
    update_buttons();
}

void PromptPanel::update_buttons() {
    const auto buttons = prompt_buttons(session_.running(), ui_.input->toPlainText());
    ui_.send->setEnabled(buttons.send);
    ui_.stop->setEnabled(buttons.stop);
}

}  // namespace agentic_cmake::gui
