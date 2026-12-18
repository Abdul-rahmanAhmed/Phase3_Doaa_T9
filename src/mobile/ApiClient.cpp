#include "ApiClient.h"

#include <QFile>
#include <QFileInfo>
#include <QJSEngine>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QUrlQuery>

namespace {
constexpr int kTimeoutMs = 15000;

QString localPath(const QUrl& url) {
    // Android pickers return content:// URLs, which QFile opens directly.
    return url.isLocalFile() ? url.toLocalFile() : url.toString();
}
} // namespace

ApiClient::ApiClient(QJSEngine& engine, QObject* parent) : QObject(parent), engine_(engine) {
    QSettings settings;
    serverUrl_ = settings.value("server/url").toString();
    token_ = settings.value("server/token").toString();
}

QString ApiClient::normalizeAddress(const QString& address) {
    QString text = address.trimmed();
    if (text.isEmpty()) return {};
    if (!text.contains("://")) text.prepend("http://");
    QUrl url(text);
    if (url.port() < 0) url.setPort(kDefaultPort);
    url.setPath({});
    return url.toString(QUrl::RemoveUserInfo | QUrl::StripTrailingSlash);
}

void ApiClient::pair(const QString& address, const QString& code, const QJSValue& callback) {
    serverUrl_ = normalizeAddress(address);
    token_.clear();
    emit pairingChanged();
    send("POST", "/api/pair", {}, {{"code", code.trimmed()}, {"device", "Erkenly mobile"}}, callback);
}

void ApiClient::forget() {
    token_.clear();
    QSettings().remove("server/token");
    emit pairingChanged();
}

void ApiClient::get(const QString& path, const QVariantMap& query, const QJSValue& callback) {
    send("GET", path, query, {}, callback);
}

void ApiClient::post(const QString& path, const QVariantMap& body, const QJSValue& callback) {
    send("POST", path, {}, body, callback);
}

void ApiClient::send(const QString& method, const QString& path, const QVariantMap& query, const QVariantMap& body,
                     const QJSValue& callback) {
    QUrl url(serverUrl_ + path);
    QUrlQuery items;
    for (auto it = query.cbegin(); it != query.cend(); ++it) items.addQueryItem(it.key(), it.value().toString());
    url.setQuery(items);

    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    request.setRawHeader("X-Erkenly-Token", token_.toUtf8());
    request.setTransferTimeout(kTimeoutMs);

    QNetworkReply* reply = method == "POST"
                               ? network_.post(request, QJsonDocument(QJsonObject::fromVariantMap(body)).toJson(QJsonDocument::Compact))
                               : network_.get(request);
    const bool pairing = path == "/api/pair";
    connect(reply, &QNetworkReply::finished, this, [this, reply, callback, pairing] { finished(reply, callback, pairing); });
}

void ApiClient::finished(QNetworkReply* reply, QJSValue callback, bool pairing) {
    reply->deleteLater();
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QJsonDocument document = QJsonDocument::fromJson(reply->readAll());
    QVariantMap response = document.object().toVariantMap();

    if (status == 0 || (response.isEmpty() && reply->error() != QNetworkReply::NoError)) {
        response = {{"ok", false},
                    {"message", tr("Cannot reach the PC (%1). Check that the Erkenly desktop app is running with "
                                   "\"Mobile\" turned on and that the phone is on the same Wi-Fi.")
                                    .arg(reply->errorString())}};
    } else if (status == 401 && !pairing) {
        forget();   // the PC no longer recognises this phone (new code or reset)
        emit connectionLost(response.value("message").toString());
    }

    const bool ok = response.value("ok").toBool();
    if (pairing && ok) {
        token_ = response.value("token").toString();
        QSettings settings;
        settings.setValue("server/url", serverUrl_);
        settings.setValue("server/token", token_);
        emit pairingChanged();
    }
    if (callback.isCallable()) callback.call({QJSValue(ok), engine_.toScriptValue(response)});
}

QString ApiClient::readFileBase64(const QUrl& url) const {
    QFile file(localPath(url));
    if (!file.open(QIODevice::ReadOnly) || file.size() > kMaxUploadBytes) return {};
    return QString::fromLatin1(file.readAll().toBase64());
}

QString ApiClient::fileName(const QUrl& url) const {
    QString name = QFileInfo(localPath(url)).fileName();
    const QString suffix = QFileInfo(name).suffix().toLower();
    if (suffix == "pdf" || suffix == "png" || suffix == "jpg" || suffix == "jpeg" || suffix == "bmp") return name;
    // Android content URLs usually end in an ID without extension: detect the type from the file itself.
    QFile file(localPath(url));
    const QByteArray head = file.open(QIODevice::ReadOnly) ? file.read(8) : QByteArray();
    if (name.isEmpty()) name = "upload";
    if (head.startsWith("%PDF")) return name + ".pdf";
    if (head.startsWith("\x89PNG")) return name + ".png";
    if (head.startsWith("BM")) return name + ".bmp";
    return name + ".jpg";
}

QString ApiClient::evidenceUrl(const QString& fineId) const {
    QUrl url(serverUrl_ + "/api/evidence");
    QUrlQuery items;
    items.addQueryItem("fine", fineId);
    items.addQueryItem("token", token_);
    url.setQuery(items);
    return url.toString();
}
