#include "loader/file_fetcher.h"

#include <fstream>
#include <system_error>
#include <iterator>
#include <utility>

// Recent libc++ names std::saturate_cast std::saturating_cast, but Qt 6.10's
// q26numeric.h still uses the old name when this macro is set (the QtNetwork
// headers include it): unset it so that Qt uses its own fallback instead.
#include <numeric>
#include <version>
#if defined(_LIBCPP_VERSION) && defined(__cpp_lib_saturation_arithmetic)
#undef __cpp_lib_saturation_arithmetic
#endif

#include <QCoreApplication>
#include <QEventLoop>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

#include "loader/remote_url.h"

namespace agentic_cmake::loader {
namespace {

std::unexpected<std::string> cannot_read(std::string_view relative_path) {
    return std::unexpected{QCoreApplication::translate("FileReader", "Cannot read %1")
                               .arg(QString::fromStdString(std::string{relative_path}))
                               .toStdString()};
}

std::expected<std::string, std::string> read_local_file(const std::filesystem::path& root,
                                                        std::string_view relative_path) {
    const auto path = root / relative_path;
    std::error_code error;
    if (!std::filesystem::is_regular_file(path, error)) {
        return cannot_read(relative_path);
    }
    std::ifstream file{path, std::ios::binary};
    if (!file) {
        return cannot_read(relative_path);
    }
    return std::string{std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{}};
}

// The reason of a failed download: the HTTP status when the server answered one, else Qt's message.
QString failure_reason(const QNetworkReply& reply) {
    const auto status = reply.attribute(QNetworkRequest::HttpStatusCodeAttribute);
    if (!status.isValid()) {
        return reply.errorString();
    }
    const auto phrase = reply.attribute(QNetworkRequest::HttpReasonPhraseAttribute).toString();
    return QCoreApplication::translate("FileReader", "HTTP %1 %2").arg(status.toInt()).arg(phrase).trimmed();
}

std::expected<std::string, std::string> download(const std::string& url, std::chrono::milliseconds timeout) {
    QNetworkAccessManager manager;
    QNetworkRequest request{QUrl{QString::fromStdString(url)}};
    request.setTransferTimeout(static_cast<int>(timeout.count()));
    QNetworkReply* reply = manager.get(request);  // owned by the manager
    QEventLoop loop;
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    loop.exec();
    if (reply->error() != QNetworkReply::NoError) {
        return std::unexpected{QCoreApplication::translate("FileReader", "Cannot download %1: %2")
                                   .arg(QString::fromStdString(url), failure_reason(*reply))
                                   .toStdString()};
    }
    return reply->readAll().toStdString();
}

}  // namespace

FileReader local_file_reader(std::filesystem::path root) {
    return [root = std::move(root)](std::string_view relative_path) { return read_local_file(root, relative_path); };
}

FileReader http_file_reader(std::string root_url, std::chrono::milliseconds timeout) {
    return [root_url = std::move(root_url), timeout](std::string_view relative_path) {
        return file_url(root_url, relative_path).and_then([timeout](const std::string& url) {
            return download(url, timeout);
        });
    };
}

}  // namespace agentic_cmake::loader
