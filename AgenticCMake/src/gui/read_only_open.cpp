#include "gui/read_only_open.h"

#include <QCoreApplication>
#include <QStringList>

#include "cmake/call_extent.h"
#include "loader/remote_url.h"
#include "loader/static_reader.h"

namespace agentic_cmake::gui {

namespace {

QString read_only_tr(const char* text) { return QCoreApplication::translate("ReadOnlyOpen", text); }

bool is_http_url(const QString& location) {
    return location.startsWith("http://", Qt::CaseInsensitive) || location.startsWith("https://", Qt::CaseInsensitive);
}

// owner/repo/tree/branch names the repository itself.
bool is_repository_branch(const QStringList& folders) {
    return folders.size() == 4 && (folders[2] == "tree" || folders[2] == "blob");
}

// The host (with its port) and the path of a URL, without its query and its fragment.
QString url_host_and_path(const QString& url) { return url.section('#', 0, 0).section('?', 0, 0).section("://", 1); }

// The host of a URL with its port; empty when it has none.
QString url_host(const QString& url) { return url_host_and_path(url).section('/', 0, 0); }

// The folders of the path of a URL, without its query, its fragment and a final CMakeLists.txt.
QStringList url_folders(const QString& url) {
    auto parts = url_host_and_path(url).section('/', 1).split('/', Qt::SkipEmptyParts);
    if (!parts.isEmpty() && parts.last() == "CMakeLists.txt") {
        parts.removeLast();
    }
    return parts;
}

// The name of a URL: its repository or its last folder, else its host; empty when it has neither.
QString url_project_name(const QString& url) {
    const auto folders = url_folders(url);
    if (folders.isEmpty()) {
        return url_host(url);
    }
    auto name = is_repository_branch(folders) ? folders[1] : folders.last();
    if (name.endsWith(".git")) {
        name.chop(4);
    }
    return name;
}

}  // namespace

FileLocation directory_location(const std::filesystem::path& source, const std::string& directory) {
    return {.file = source / directory / "CMakeLists.txt", .first_line = 1, .last_line = 1};
}

std::optional<FileLocation> definition_location(const model::Project& project, const std::filesystem::path& source,
                                                const std::string& name, const FileReader& read) {
    const auto target = project.find_target(name);
    if (!target) {
        return std::nullopt;
    }
    FileLocation location{.file = source / target->definition_file};
    if (const auto last_line = cmake::call_last_line(read(location.file), target->definition_line)) {
        location.first_line = target->definition_line;
        location.last_line = *last_line;
    }
    return location;
}

QString read_only_title(const QString& location) { return read_only_tr("%1 (read-only)").arg(location); }

std::string read_only_project_name(const QString& location) {
    const auto name = is_http_url(location)
                          ? url_project_name(location)
                          : QString::fromStdString(
                                std::filesystem::path{location.toStdString()}.parent_path().filename().string());
    return (name.isEmpty() ? location : name).toStdString();
}

ReaderChoice reader_choice(const QString& location) {
    if (is_http_url(location)) {
        return {.kind = ReaderKind::Http, .root = loader::root_cmakelists_url(location.toStdString())};
    }
    return {.kind = ReaderKind::Local,
            .root = std::filesystem::path{location.toStdString()}.parent_path().string()};
}

loader::FileReader make_reader(const ReaderChoice& choice) {
    return choice.kind == ReaderKind::Http ? loader::http_file_reader(choice.root)
                                           : loader::local_file_reader(choice.root);
}

QString missing_files_text(const std::vector<loader::MissingFile>& missing_files) {
    if (missing_files.empty()) {
        return {};
    }
    auto text = read_only_tr("These files could not be read:");
    for (const auto& missing : missing_files) {
        text += '\n' + read_only_tr("%1: %2").arg(QString::fromStdString(missing.path),
                                                   QString::fromStdString(missing.error));
    }
    return text;
}

std::unique_ptr<loader::ProjectSource> read_only_source(loader::FileReader read_file) {
    return std::make_unique<loader::StaticProjectSource>(std::move(read_file));
}

FileLocation read_only_directory_location(const std::string& directory) {
    auto location = directory_location({}, directory);
    location.file = location.file.lexically_normal();
    return location;
}

std::string read_only_text(const loader::FileTexts& texts, const std::filesystem::path& file) {
    const auto text = texts.find(file.lexically_normal().generic_string());
    return text == texts.end() ? std::string{} : text->second;
}

std::optional<FileLocation> read_only_definition_location(const model::Project& project,
                                                          const loader::FileTexts& texts, const std::string& name) {
    return definition_location(project, {}, name,
                               [&texts](const std::filesystem::path& file) { return read_only_text(texts, file); });
}

}  // namespace agentic_cmake::gui
