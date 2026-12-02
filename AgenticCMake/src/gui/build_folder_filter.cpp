#include "gui/build_folder_filter.h"

#include <system_error>
#include <utility>

#include <QCoreApplication>
#include <QFileSystemModel>
#include <QSortFilterProxyModel>

#include "cmake/build_folder.h"

namespace agentic_cmake::gui {

namespace {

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

}  // namespace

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

BuildFolderDialog::BuildFolderDialog(std::filesystem::path source, QWidget* parent)
    : QFileDialog(parent), source_(std::move(source)) {
    setWindowTitle(QCoreApplication::translate("BuildFolderDialog", "Choose the build folder"));
    setFileMode(QFileDialog::Directory);
    setOption(QFileDialog::ShowDirsOnly);
    setOption(QFileDialog::DontUseNativeDialog);
    setProxyModel(new BuildFolderProxy(source_, this));
    setDirectory(QString::fromStdString(source_.string()));
}

void BuildFolderDialog::accept() {
    const QStringList files = selectedFiles();
    if (!files.isEmpty() &&
        build_folder_choice(files.front().toStdString(), source_) == FolderChoice::Selectable) {
        QFileDialog::accept();
    }
}

}  // namespace agentic_cmake::gui
