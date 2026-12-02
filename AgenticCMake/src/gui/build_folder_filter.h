#pragma once

#include <filesystem>
#include <optional>

#include <QFileDialog>

#include "gui/fwd_decls.h"

namespace agentic_cmake::gui {

// What the build folder "Browse…" dialog may do with a folder.
enum class FolderChoice {
    Selectable,  // a valid build folder of the source
    BrowseOnly,  // no cache: it may contain a build folder of the source
    Rejected,    // its cache belongs to another source
};

// The options of every "Browse…" file dialog: the Qt dialog, never the native one, which may not show.
QFileDialog::Options browse_dialog_options();

// The CMAKE_HOME_DIRECTORY of the CMakeCache.txt of `folder`, or nothing when it has no readable one.
std::optional<std::filesystem::path> source_of_build_folder(const std::filesystem::path& folder);

// With an empty source, any folder whose cache names its source is selectable.
FolderChoice build_folder_choice(const std::filesystem::path& folder, const std::filesystem::path& source);

// A folder dialog that browses every folder but only accepts a valid build folder of the source.
class BuildFolderDialog : public QFileDialog {
public:
    explicit BuildFolderDialog(std::filesystem::path source, QWidget* parent = nullptr);

    void accept() override;

private:
    std::filesystem::path source_;
};

}  // namespace agentic_cmake::gui
