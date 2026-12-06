#pragma once

#include <QString>
#include <QWidget>

#include "ai/fwd_decls.h"
#include "gui/fwd_decls.h"
#include "ui_prompt_panel.h"

namespace agentic_cmake::gui {

// The enabled state of the buttons Send and Stop.
struct PromptButtons {
    bool send = false;
    bool stop = false;

    bool operator==(const PromptButtons&) const = default;
};

// Send needs no prompt running and an input with a character other than white space; Stop needs a prompt running.
PromptButtons prompt_buttons(bool running, const QString& input);

// Ctrl+Return (or Ctrl+Enter of the keypad) in the input sends it. On macOS, Qt names the Command key
// Qt::ControlModifier and the Control key Qt::MetaModifier: both send, so that the key named by the
// placeholder, Ctrl, sends on every platform.
bool is_send_key(int key, Qt::KeyboardModifiers modifiers);

// What the panel does with its input after an action.
enum class InputAfter { Keep, Clear };

// Gives the input to the session when Send is enabled; the input is emptied when the session took it.
InputAfter send_input(ai::PromptSession& session, const QString& input);
// Stops the running prompt.
InputAfter stop_prompt(ai::PromptSession& session);
// Starts a new conversation.
InputAfter start_new_conversation(ai::PromptSession& session);

// The "Prompt" panel: the transcript of the session, the input and the buttons Send, Stop and New conversation.
class PromptPanel : public QWidget {
public:
    // The session must outlive the panel.
    explicit PromptPanel(ai::PromptSession& session, QWidget* parent = nullptr);

private:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void apply(InputAfter after);
    void update_buttons();

    Ui::PromptPanel ui_;
    ai::PromptSession& session_;
};

}  // namespace agentic_cmake::gui
