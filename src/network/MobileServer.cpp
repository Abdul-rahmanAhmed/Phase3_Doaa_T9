#include "MobileServer.h"

#include "ApiRouter.h"

#include <QDateTime>
#include <QHostAddress>
#include <QNetworkInterface>
#include <QTcpSocket>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>

#include <algorithm>

namespace {
constexpr int kMaxHeaderBytes = 16 * 1024;
constexpr int kIdleTimeoutMs = 30000;

QByteArray reason(int status) {
    switch (status) {
    case 200: return "OK";
    case 400: return "Bad Request";
    case 401: return "Unauthorized";
    case 403: return "Forbidden";
    case 404: return "Not Found";
    case 413: return "Payload Too Large";
    default: return status >= 500 ? "Internal Server Error" : "Error";
    }
}
} // namespace

MobileServer::MobileServer(ApiRouter& router, QObject* parent) : QObject(parent), router_(router) {
    connect(&server_, &QTcpServer::newConnection, this, &MobileServer::acceptConnections);
}

MobileServer::~MobileServer() { stop(); }

bool MobileServer::start(quint16 port) {
    if (server_.isListening()) return true;
    if (!server_.listen(QHostAddress::AnyIPv4, port)) {
        lastError_ = server_.errorString();
        return false;
    }
    lastError_.clear();
    emit runningChanged(true);
    return true;
}

void MobileServer::stop() {
    if (!server_.isListening()) return;
    server_.close();
    // abort() emits disconnected(), which edits buffers_: iterate over a copy.
    const QList<QTcpSocket*> sockets = buffers_.keys();
    buffers_.clear();
    for (QTcpSocket* socket : sockets) socket->abort();
    emit runningChanged(false);
}

QStringList MobileServer::addresses() const {
    // Wi-Fi first, then wired; virtual adapters (WSL, Hyper-V, VirtualBox, VPN ...) and
    // self-assigned 169.254.x.x addresses are left out because a phone cannot reach them.
    struct Candidate { int rank; QString url; };
    QList<Candidate> found;
    const quint16 shownPort = server_.isListening() ? port() : kDefaultPort;
    for (const QNetworkInterface& interface : QNetworkInterface::allInterfaces()) {
        const auto flags = interface.flags();
        if (!(flags & QNetworkInterface::IsUp) || !(flags & QNetworkInterface::IsRunning) ||
            (flags & QNetworkInterface::IsLoopBack))
            continue;
        const QString name = (interface.humanReadableName() + ' ' + interface.name()).toLower();
        const bool isVirtual = interface.type() == QNetworkInterface::Virtual ||
                               name.contains("vethernet") || name.contains("virtual") || name.contains("vmware") ||
                               name.contains("hyper-v") || name.contains("wsl") || name.contains("docker") ||
                               name.contains("vpn") || name.contains("tailscale") || name.contains("zerotier");
        const int rank = isVirtual ? 3 : interface.type() == QNetworkInterface::Wifi || name.contains("wi-fi") || name.contains("wlan") ? 0
                         : interface.type() == QNetworkInterface::Ethernet ? 1 : 2;
        for (const QNetworkAddressEntry& entry : interface.addressEntries()) {
            const QHostAddress address = entry.ip();
            if (address.protocol() != QAbstractSocket::IPv4Protocol || address.isLoopback() || address.isLinkLocal())
                continue;
            found.push_back({rank, QStringLiteral("http://%1:%2").arg(address.toString()).arg(shownPort)});
        }
    }
    std::stable_sort(found.begin(), found.end(), [](const Candidate& a, const Candidate& b) { return a.rank < b.rank; });
    const bool hasReal = !found.isEmpty() && found.front().rank < 3;
    QStringList result;
    for (const Candidate& candidate : found)
        if (!hasReal || candidate.rank < 3) result << candidate.url;
    return result;
}

void MobileServer::acceptConnections() {
    while (QTcpSocket* socket = server_.nextPendingConnection()) {
        buffers_.insert(socket, {});
        connect(socket, &QTcpSocket::readyRead, this, [this, socket] { readFrom(socket); });
        connect(socket, &QTcpSocket::disconnected, this, [this, socket] {
            buffers_.remove(socket);
            socket->deleteLater();
        });
        QTimer::singleShot(kIdleTimeoutMs, socket, [socket] { socket->abort(); });   // drop stalled clients
    }
}

void MobileServer::readFrom(QTcpSocket* socket) {
    if (!buffers_.contains(socket)) return;
    QByteArray& buffer = buffers_[socket];
    buffer += socket->readAll();

    const int headerEnd = buffer.indexOf("\r\n\r\n");
    if (headerEnd < 0) {
        if (buffer.size() > kMaxHeaderBytes) respond(socket, 400, "application/json", R"({"ok":false,"message":"Header too large"})");
        return;
    }

    // Request line and headers.
    const QList<QByteArray> lines = buffer.left(headerEnd).split('\n');
    const QList<QByteArray> requestLine = lines.value(0).trimmed().split(' ');
    if (requestLine.size() < 2) {
        respond(socket, 400, "application/json", R"({"ok":false,"message":"Malformed request"})");
        return;
    }
    QHash<QByteArray, QByteArray> headers;
    for (int i = 1; i < lines.size(); ++i) {
        const int colon = lines[i].indexOf(':');
        if (colon > 0) headers.insert(lines[i].left(colon).trimmed().toLower(), lines[i].mid(colon + 1).trimmed());
    }
    const qint64 length = headers.value("content-length", "0").toLongLong();
    if (length < 0 || length > kMaxBodyBytes) {
        respond(socket, 413, "application/json", R"({"ok":false,"message":"The upload is too large"})");
        return;
    }
    if (buffer.size() - (headerEnd + 4) < length) return;   // wait for the rest of the body

    const QUrl url(QString::fromUtf8(requestLine[1]));
    ApiRequest request;
    request.method = requestLine[0].toUpper().toStdString();
    request.path = url.path().toStdString();
    for (const auto& item : QUrlQuery(url).queryItems(QUrl::FullyDecoded))
        request.query[item.first.toStdString()] = item.second.toStdString();
    request.body = buffer.mid(headerEnd + 4, static_cast<int>(length)).toStdString();
    request.token = headers.value("x-erkenly-token").toStdString();
    if (request.token.empty() && request.query.count("token")) request.token = request.query["token"];

    const QString peer = socket->peerAddress().toString();
    const ApiResponse response = router_.handle(request);
    respond(socket, response.status, QByteArray::fromStdString(response.contentType), QByteArray::fromStdString(response.body));
    const QString summary = QStringLiteral("%1  %2  %3  ->  %4")
                                .arg(QDateTime::currentDateTime().toString("hh:mm:ss"), peer,
                                     QString::fromStdString(request.method + " " + request.path))
                                .arg(response.status);
    recent_.prepend(summary);
    while (recent_.size() > kMaxRecent) recent_.removeLast();
    emit requestHandled(summary);
}

void MobileServer::respond(QTcpSocket* socket, int status, const QByteArray& contentType, const QByteArray& body) {
    buffers_.remove(socket);
    QByteArray out = "HTTP/1.1 " + QByteArray::number(status) + ' ' + reason(status) + "\r\n";
    out += "Content-Type: " + contentType + "\r\n";
    out += "Content-Length: " + QByteArray::number(body.size()) + "\r\n";
    out += "Cache-Control: no-store\r\nConnection: close\r\n\r\n";
    out += body;
    socket->write(out);
    socket->disconnectFromHost();   // closes once everything is written
}
