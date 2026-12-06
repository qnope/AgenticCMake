#include "ai/openai_provider.h"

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
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

#include "ai/chat.h"
#include "ai/openai_format.h"

namespace agentic_cmake::ai {

namespace {

constexpr const char* Context = "OpenAiProvider";

QNetworkRequest http_request(const settings::ProviderConfig& config, std::chrono::milliseconds timeout) {
    QNetworkRequest request{QUrl{QString::fromStdString(openai_endpoint(config.base_url))}};
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    request.setRawHeader("Authorization", QByteArray::fromStdString("Bearer " + config.api_key));
    request.setTransferTimeout(timeout);
    return request;
}

// The result of a finished reply: the HTTP answer when the server gave one, else why none came.
ChatResult read_reply(QNetworkReply& reply) {
    const auto status = reply.attribute(QNetworkRequest::HttpStatusCodeAttribute);
    if (status.isValid()) {
        return read_openai_response(status.toInt(), reply.readAll().toStdString());
    }
    if (reply.error() == QNetworkReply::TimeoutError) {
        return std::unexpected{QCoreApplication::translate(Context, "The provider did not answer in time").toStdString()};
    }
    return std::unexpected{QCoreApplication::translate(Context, "Cannot reach %1: %2")
                               .arg(reply.url().toString(), reply.errorString())
                               .toStdString()};
}

}  // namespace

OpenAiProvider::OpenAiProvider(settings::ProviderConfig config, std::chrono::milliseconds timeout)
    : config_{std::move(config)}, timeout_{timeout}, manager_{std::make_unique<QNetworkAccessManager>()} {}

OpenAiProvider::~OpenAiProvider() {
    while (!pending_.empty()) {
        cancel(pending_.begin()->first);
    }
}

RequestId OpenAiProvider::send(const ChatRequest& request, ReplyCallback callback) {
    const RequestId id = next_id_++;
    const auto body = openai_request_body(request, config_.model).dump();
    QNetworkReply* reply = manager_->post(http_request(config_, timeout_), QByteArray::fromStdString(body));
    pending_.emplace(id, reply);
    QObject::connect(reply, &QNetworkReply::finished, reply,
                     [this, id, reply, callback = std::move(callback)] { finish(id, reply, callback); });
    return id;
}

void OpenAiProvider::cancel(RequestId id) {
    const auto found = pending_.find(id);
    if (found == pending_.end()) {
        return;
    }
    QNetworkReply* reply = found->second;
    pending_.erase(found);
    QObject::disconnect(reply, nullptr, nullptr, nullptr);
    reply->abort();
    reply->deleteLater();
}

void OpenAiProvider::finish(RequestId id, QNetworkReply* reply, const ReplyCallback& callback) {
    pending_.erase(id);
    auto result = read_reply(*reply);
    reply->deleteLater();
    callback(std::move(result));
}

}  // namespace agentic_cmake::ai
