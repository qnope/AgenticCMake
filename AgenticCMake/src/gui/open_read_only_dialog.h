#pragma once

#include <QDialog>
#include <QString>

#include "gui/fwd_decls.h"
#include "ui_open_read_only_dialog.h"

namespace agentic_cmake::gui {

// Whether the "Open read-only / remote" dialog may be accepted, and why not.
struct OpenReadOnlyCheck {
    bool ok = false;
    QString message;  // empty when the text is accepted
};

// Accepts an existing local CMakeLists.txt or an http:// or https:// URL with a host; refuses anything else with
// a message that says why. Nothing is downloaded.
OpenReadOnlyCheck open_read_only_check(const QString& text);

// Asks for a local CMakeLists.txt or the URL of a remote project, with no build folder.
class OpenReadOnlyDialog : public QDialog {
public:
    explicit OpenReadOnlyDialog(QWidget* parent = nullptr);

    // The local path or the URL typed, without its surrounding spaces.
    QString location() const;

private:
    void validate();
    void browse();

    Ui::OpenReadOnlyDialog ui_;
};

}  // namespace agentic_cmake::gui
