#pragma once

#include <filesystem>
#include <string>

#include <QDialog>
#include <QString>

#include "gui/fwd_decls.h"
#include "ui_new_project_dialog.h"

namespace agentic_cmake::gui {

// Whether the new project dialog may be accepted, and why not.
struct NewProjectCheck {
    bool ok = false;
    QString message;  // empty when the project can be created
};

// Accepts the name and the parent folder typed when the new project can be created there.
NewProjectCheck new_project_check(const QString& name, const QString& parent_folder);

// Asks for the name of a new project and the folder where its own folder is created.
class NewProjectDialog : public QDialog {
public:
    explicit NewProjectDialog(QWidget* parent = nullptr);

    std::string name() const;

    std::filesystem::path parent_folder() const;

private:
    void validate();
    void browse_parent_folder();

    Ui::NewProjectDialog ui_;
};

}  // namespace agentic_cmake::gui
