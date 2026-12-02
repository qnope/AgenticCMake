#include "gui/build_folder_filter.h"

#include <algorithm>
#include <system_error>
#include <utility>

#include <QCoreApplication>
#include <QFileSystemModel>
#include <QSortFilterProxyModel>

#include "cmake/build_folder.h"
#include "cmake/cmake_cache.h"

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

QFileDialog::Options browse_dialog_options() { return QFileDialog::DontUseNativeDialog; }

std::optional<std::filesystem::path> source_of_build_folder(const std::filesystem::path& folder) {
    std::error_code error;
    const auto cache_path = folder / "CMakeCache.txt";
    if (!std::filesystem::is_regular_file(cache_path, error)) {
        return std::nullopt;
    }
    const auto entries = cmake::read_cmake_cache(cache_path);
    if (!entries) {
        return std::nullopt;
    }
    const auto home = std::ranges::find(*entries, std::string("CMAKE_HOME_DIRECTORY"), &cmake::CacheEntry::name);
    if (home == entries->end()) {
        return std::nullopt;
    }
    // CMake writes the path with "/": give it the separators of the platform, like the other fields.
    return std::filesystem::path(home->value).make_preferred();
}

FolderChoice build_folder_choice(const std::filesystem::path& folder, const std::filesystem::path& source) {
    const bool selectable = source.empty() ? source_of_build_folder(folder).has_value()
                                           : cmake::check_build_folder(folder, source).has_value();
    if (selectable) {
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
    setOptions(browse_dialog_options() | QFileDialog::ShowDirsOnly);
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
