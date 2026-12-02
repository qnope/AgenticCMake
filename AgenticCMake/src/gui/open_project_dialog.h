#pragma once

#include <filesystem>
#include <optional>

#include <QDialog>
#include <QString>

#include "gui/fwd_decls.h"
#include "ui_open_project_dialog.h"

namespace agentic_cmake::gui {

// Whether the dialog may be accepted, and why not.
struct OpenProjectCheck {
    bool ok = false;
    QString message;  // empty unless the build folder cannot be used
};

// The build folder typed in the field, or none when it is blank.
std::optional<std::filesystem::path> parse_build_folder(const QString& text);

bool cmake_lists_exists(const QString& cmake_lists);

// The text the build folder field gets when the CMakeLists.txt path changes: the default build folder of
// its source, or empty when it has none; nothing when the CMakeLists.txt does not exist.
std::optional<QString> prefilled_build_folder(const QString& cmake_lists);

// The CMakeLists.txt of the source of the build folder `folder`, or nothing when it has no readable cache.
std::optional<QString> cmake_lists_of_build_folder(const QString& folder);

// Accepts an existing CMakeLists.txt with no build folder or a usable build folder of its source.
OpenProjectCheck open_project_check(const QString& cmake_lists, const QString& build_text);

// Asks for a CMakeLists.txt and an optional build folder of its source.
class OpenProjectDialog : public QDialog {
public:
    explicit OpenProjectDialog(QWidget* parent = nullptr);

    std::filesystem::path cmake_lists_path() const;

    std::optional<std::filesystem::path> build_folder() const;

private:
    std::filesystem::path source() const;
    void on_cmake_lists_changed();
    void validate();
    // Grows the dialog so the shown message and the fields are never clipped.
    void grow_to_fit();
    void browse_cmake_lists();
    void browse_build_folder();

    Ui::OpenProjectDialog ui_;
};

}  // namespace agentic_cmake::gui
