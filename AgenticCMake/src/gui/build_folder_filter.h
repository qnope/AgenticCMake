#pragma once

#include <filesystem>

#include <QFileDialog>

#include "gui/fwd_decls.h"

namespace agentic_cmake::gui {

// What the build folder "Browse…" dialog may do with a folder.
enum class FolderChoice {
    Selectable,  // a valid build folder of the source
    BrowseOnly,  // no cache: it may contain a build folder of the source
    Rejected,    // its cache belongs to another source
};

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
