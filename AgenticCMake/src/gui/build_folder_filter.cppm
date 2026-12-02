module;

#include <QCoreApplication>
#include <QFileDialog>
#include <QFileSystemModel>
#include <QSortFilterProxyModel>
#include <QStringList>

#include <filesystem>
#include <system_error>
#include <utility>

export module agentic_cmake.gui.build_folder_filter;

import agentic_cmake.cmake.build_folder;

export namespace agentic_cmake::gui {

// What the build folder "Browse…" dialog may do with a folder.
enum class FolderChoice {
    Selectable,  // a valid build folder of the source
    BrowseOnly,  // no cache: it may contain a build folder of the source
    Rejected,    // its cache belongs to another source
};

FolderChoice build_folder_choice(const std::filesystem::path& folder, const std::filesystem::path& source) {
    if (cmake::check_build_folder(folder, source)) {
        return FolderChoice::Selectable;
    }
    std::error_code error;
    if (std::filesystem::is_regular_file(folder / "CMakeCache.txt", error)) {
        return FolderChoice::Rejected;
    }
    return FolderChoice::BrowseOnly;
}

// Hides the folders whose cache belongs to another source.
class BuildFolderProxy : public QSortFilterProxyModel {
public:
    explicit BuildFolderProxy(std::filesystem::path source, QObject* parent = nullptr)
        : QSortFilterProxyModel(parent), source_(std::move(source)) {}

protected:
    bool filterAcceptsRow(int row, const QModelIndex& parent) const override {
        const auto* files = qobject_cast<QFileSystemModel*>(sourceModel());
        if (files == nullptr) {
            return true;
        }
        const auto path = files->filePath(files->index(row, 0, parent)).toStdString();
        return build_folder_choice(path, source_) != FolderChoice::Rejected;
    }

private:
    std::filesystem::path source_;
};

// A folder dialog that browses every folder but only accepts a valid build folder of the source.
class BuildFolderDialog : public QFileDialog {
public:
    BuildFolderDialog(std::filesystem::path source, QWidget* parent = nullptr)
        : QFileDialog(parent), source_(std::move(source)) {
        setWindowTitle(QCoreApplication::translate("BuildFolderDialog", "Choose the build folder"));
        setFileMode(QFileDialog::Directory);
        setOption(QFileDialog::ShowDirsOnly);
        setOption(QFileDialog::DontUseNativeDialog);
        setProxyModel(new BuildFolderProxy(source_, this));
        setDirectory(QString::fromStdString(source_.string()));
    }

    void accept() override {
        const QStringList files = selectedFiles();
        if (!files.isEmpty() &&
            build_folder_choice(files.front().toStdString(), source_) == FolderChoice::Selectable) {
            QFileDialog::accept();
        }
    }

private:
    std::filesystem::path source_;
};

}  // namespace agentic_cmake::gui
