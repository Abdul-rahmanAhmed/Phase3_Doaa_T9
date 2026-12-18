#pragma once
// ---------------------------------------------------------------------------
// MobileServer  (EXTRA - network adapter of the desktop app)
//
// A minimal HTTP/1.1 server on the local Wi-Fi so the Erkenly mobile app can
// use the PC's data. It only parses HTTP and hands each request to the
// ApiRouter; all rules stay in the model and controllers. Runs in the GUI
// thread, so requests never race with the desktop screens.
// ---------------------------------------------------------------------------
#include <QHash>
#include <QObject>
#include <QStringList>
#include <QTcpServer>

class ApiRouter;
class QTcpSocket;

class MobileServer : public QObject {
    Q_OBJECT
public:
    static constexpr quint16 kDefaultPort = 8765;
    static constexpr qint64 kMaxBodyBytes = 12 * 1024 * 1024;   // a 5 MB document as base64 + JSON

    MobileServer(ApiRouter& router, QObject* parent = nullptr);
    ~MobileServer() override;

    bool start(quint16 port = kDefaultPort);
    void stop();
    bool isRunning() const { return server_.isListening(); }
    quint16 port() const { return server_.serverPort(); }
    QString lastError() const { return lastError_; }

    // Addresses a phone on the same network can use, e.g. "http://192.168.1.20:8765".
    QStringList addresses() const;

    // The last kMaxRecent requests, newest first (shown in the connection window).
    static constexpr int kMaxRecent = 50;
    QStringList recentRequests() const { return recent_; }

signals:
    void runningChanged(bool running);
    void requestHandled(const QString& summary);   // for the activity log

private:
    void acceptConnections();
    void readFrom(QTcpSocket* socket);
    void respond(QTcpSocket* socket, int status, const QByteArray& contentType, const QByteArray& body);

    ApiRouter& router_;
    QTcpServer server_;
    QHash<QTcpSocket*, QByteArray> buffers_;
    QString lastError_;
    QStringList recent_;
};
