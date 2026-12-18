#pragma once
// ---------------------------------------------------------------------------
// ApiClient  (EXTRA - controller of the mobile app)
//
// The mobile app keeps no data of its own: every screen asks the Erkenly
// desktop app on the PC (ApiRouter behind MobileServer) over the Wi-Fi.
// This class sends those JSON requests, remembers the PC address and the
// pairing token, and reads files picked on the phone for uploading.
// ---------------------------------------------------------------------------
#include <QJSValue>
#include <QNetworkAccessManager>
#include <QObject>
#include <QString>
#include <QUrl>
#include <QVariantMap>

class QJSEngine;
class QNetworkReply;

class ApiClient : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString serverUrl READ serverUrl NOTIFY pairingChanged)
    Q_PROPERTY(bool paired READ paired NOTIFY pairingChanged)

public:
    static constexpr int kDefaultPort = 8765;
    static constexpr qint64 kMaxUploadBytes = 8 * 1024 * 1024;

    explicit ApiClient(QJSEngine& engine, QObject* parent = nullptr);

    QString serverUrl() const { return serverUrl_; }
    bool paired() const { return !token_.isEmpty(); }

    // "192.168.1.20" -> "http://192.168.1.20:8765" (port and scheme added when missing).
    Q_INVOKABLE static QString normalizeAddress(const QString& address);
    Q_INVOKABLE void pair(const QString& address, const QString& code, const QJSValue& callback);
    Q_INVOKABLE void forget();

    // callback(ok, response): response is the JSON object returned by the PC.
    Q_INVOKABLE void get(const QString& path, const QVariantMap& query, const QJSValue& callback);
    Q_INVOKABLE void post(const QString& path, const QVariantMap& body, const QJSValue& callback);

    // Files picked with the phone's file chooser (file:// or Android content:// URLs).
    Q_INVOKABLE QString readFileBase64(const QUrl& url) const;
    Q_INVOKABLE QString fileName(const QUrl& url) const;
    Q_INVOKABLE QString evidenceUrl(const QString& fineId) const;

signals:
    void pairingChanged();
    void connectionLost(const QString& message);   // the PC no longer knows this phone

private:
    void send(const QString& method, const QString& path, const QVariantMap& query, const QVariantMap& body,
              const QJSValue& callback);
    void finished(QNetworkReply* reply, QJSValue callback, bool pairing);

    QJSEngine& engine_;
    QNetworkAccessManager network_;
    QString serverUrl_;
    QString token_;
};
