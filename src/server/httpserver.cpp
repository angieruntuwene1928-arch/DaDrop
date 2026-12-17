#include "httpserver.h"
#include "webpage.h"
#include "util/fileicons.h"

#include <QDir>
#include <QFileInfo>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSysInfo>
#include <QTcpSocket>
#include <QUrl>
#include <QUuid>

namespace {

constexpr qint64 kMaxTextBytes = 1024 * 1024;
constexpr int kMaxHeaderBytes = 16 * 1024;

// Removes folders and characters Windows does not allow, so a phone can never
// write outside the save folder (for example with "../").
QString safeFileName(const QString &raw)
{
    QString name = QFileInfo(raw).fileName();
    const QString bad = QStringLiteral("\\/:*?\"<>|");
    for (const QChar &c : bad)
        name.replace(c, QChar('_'));
    name = name.trimmed();
    while (name.startsWith(QChar('.')))
        name.remove(0, 1);
    if (name.isEmpty())
        name = QStringLiteral("file");
    return name.left(200);
}

// If "photo.jpg" exists, returns "photo (1).jpg", and so on.
QString uniquePath(const QString &folder, const QString &name)
{
    const QDir dir(folder);
    QString candidate = dir.filePath(name);
    if (!QFileInfo::exists(candidate))
        return candidate;

    const QFileInfo info(name);
    const QString base = info.completeBaseName();
    const QString suffix = info.suffix().isEmpty() ? QString() : "." + info.suffix();
    for (int i = 1; i < 10000; ++i) {
        candidate = dir.filePath(QString("%1 (%2)%3").arg(base).arg(i).arg(suffix));
        if (!QFileInfo::exists(candidate))
            return candidate;
    }
    return dir.filePath(name);
}

QByteArray reasonPhrase(int status)
{
    switch (status) {
    case 200: return "OK";
    case 206: return "Partial Content";
    case 400: return "Bad Request";
    case 404: return "Not Found";
    case 413: return "Payload Too Large";
    case 416: return "Range Not Satisfiable";
    case 431: return "Request Header Fields Too Large";
    default:  return "Internal Server Error";
    }
}

// Turns the browser's self-description into a short label for the laptop window.
QString deviceLabelFromAgent(const QString &ua)
{
    if (ua.contains("iPhone"))
        return QStringLiteral("iPhone");
    if (ua.contains("iPad"))
        return QStringLiteral("iPad");
    if (ua.contains("Android"))
        return ua.contains("Mobile") ? QStringLiteral("Android phone") : QStringLiteral("Android tablet");
    if (ua.contains("Windows"))
        return QStringLiteral("Windows PC");
    if (ua.contains("Macintosh"))
        return QStringLiteral("Mac");
    if (ua.contains("Linux"))
        return QStringLiteral("Linux device");
    return QStringLiteral("Device");
}

} // namespace

HttpServer::HttpServer(QObject *parent)
    : QObject(parent)
{
    m_session = QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);

    connect(&m_server, &QTcpServer::newConnection, this, &HttpServer::onNewConnection);

    m_presenceTimer.setInterval(2000);
    connect(&m_presenceTimer, &QTimer::timeout, this, &HttpServer::updateClientCount);
    m_presenceTimer.start();
}

bool HttpServer::start(quint16 port)
{
    if (m_server.isListening())
        return true;
    if (!m_server.listen(QHostAddress::AnyIPv4, port)) {
        emit errorOccurred(m_server.errorString());
        return false;
    }
    return true;
}

void HttpServer::stop()
{
    m_server.close();
    const auto sockets = m_connections.keys();
    for (QTcpSocket *socket : sockets)
        socket->abort();
}

bool HttpServer::isRunning() const { return m_server.isListening(); }
quint16 HttpServer::port() const { return m_server.serverPort(); }
void HttpServer::setSaveFolder(const QString &folder) { m_saveFolder = folder; }
QString HttpServer::saveFolder() const { return m_saveFolder; }

// ---- Shared items (laptop -> phone) ---------------------------------------

int HttpServer::addSharedFile(const QString &path)
{
    const QFileInfo info(path);
    if (!info.isFile())
        return -1;
    SharedItem item;
    item.id = m_nextId++;
    item.type = QStringLiteral("file");
    item.name = info.fileName();
    item.path = info.absoluteFilePath();
    item.size = info.size();
    m_shared.prepend(item);
    return item.id;
}

int HttpServer::addSharedText(const QString &text)
{
    if (text.trimmed().isEmpty())
        return -1;
    SharedItem item;
    item.id = m_nextId++;
    item.type = QStringLiteral("text");
    item.text = text;
    m_shared.prepend(item);
    return item.id;
}

void HttpServer::removeShared(int id)
{
    m_shared.removeIf([id](const SharedItem &item) { return item.id == id; });
}

void HttpServer::clearShared() { m_shared.clear(); }
QList<HttpServer::SharedItem> HttpServer::sharedItems() const { return m_shared; }

QByteArray HttpServer::sharedJson() const
{
    QJsonArray array;
    for (const SharedItem &item : m_shared) {
        QJsonObject obj;
        obj["id"] = item.id;
        obj["type"] = item.type;
        obj["name"] = item.name;
        obj["text"] = item.text;
        obj["size"] = static_cast<double>(item.size);
        const bool isFile = item.type == "file";
        const QString kind = isFile ? FileIcons::kindForName(item.name) : QStringLiteral("text");
        obj["kind"] = kind;
        obj["preview"] = isFile && FileIcons::isPreviewable(kind);
        array.append(obj);
    }
    QJsonObject root;
    root["session"] = m_session;
    root["items"] = array;
    return QJsonDocument(root).toJson(QJsonDocument::Compact);
}

QString HttpServer::deviceName() const
{
    return QSysInfo::machineHostName();
}

int HttpServer::connectedClients() const { return m_clientCount; }

// ---- Connected devices -----------------------------------------------------

// Remembers when each device (by IP address) last talked to us.
void HttpServer::touchClient(QTcpSocket *socket, const QString &userAgent)
{
    QString ip = socket->peerAddress().toString();
    ip.remove(QStringLiteral("::ffff:"));
    m_lastSeen.insert(ip, QDateTime::currentDateTime());
    m_labels.insert(ip, deviceLabelFromAgent(userAgent));
    updateClientCount();
}

// A device counts as connected if it was seen in the last 8 seconds.
// The phone page checks in every 3 seconds, so this stays accurate.
void HttpServer::updateClientCount()
{
    const QDateTime now = QDateTime::currentDateTime();
    QStringList devices;
    for (auto it = m_lastSeen.begin(); it != m_lastSeen.end();) {
        if (it.value().secsTo(now) > 8) {
            m_labels.remove(it.key());
            it = m_lastSeen.erase(it);
        } else {
            devices << m_labels.value(it.key()) + " (" + it.key() + ")";
            ++it;
        }
    }
    devices.sort();
    m_clientCount = static_cast<int>(devices.size());
    if (devices != m_deviceList) {
        m_deviceList = devices;
        emit connectedClientsChanged(devices);
    }
}

// ---- Connections -----------------------------------------------------------

void HttpServer::onNewConnection()
{
    while (m_server.hasPendingConnections()) {
        QTcpSocket *socket = m_server.nextPendingConnection();
        m_connections.insert(socket, std::make_shared<Connection>());
        connect(socket, &QTcpSocket::readyRead, this, [this, socket] { onReadyRead(socket); });
        connect(socket, &QTcpSocket::bytesWritten, this, [this, socket] { pumpFile(socket); });
        connect(socket, &QTcpSocket::disconnected, this, [this, socket] { closeConnection(socket); });
    }
}

void HttpServer::closeConnection(QTcpSocket *socket)
{
    const ConnPtr conn = m_connections.take(socket);
    // A transfer that did not finish must not leave a half-written file behind.
    if (conn && conn->file && !conn->finished) {
        conn->file->close();
        conn->file->remove();
    }
    socket->deleteLater();
}

void HttpServer::onReadyRead(QTcpSocket *socket)
{
    const ConnPtr conn = m_connections.value(socket);
    if (!conn || conn->responded) {
        socket->readAll();
        return;
    }

    QByteArray data = socket->readAll();

    if (!conn->headersDone) {
        conn->buffer.append(data);
        const int end = conn->buffer.indexOf("\r\n\r\n");
        if (end < 0) {
            if (conn->buffer.size() > kMaxHeaderBytes)
                respond(socket, conn, 431, "text/plain", "Headers too large");
            return;
        }
        const QByteArray head = conn->buffer.left(end);
        data = conn->buffer.mid(end + 4);
        conn->buffer.clear();

        if (!parseHead(*conn, head)) {
            respond(socket, conn, 400, "text/plain", "Bad request");
            return;
        }
        conn->headersDone = true;
        if (!beginRequest(socket, conn))
            return;
    }

    if (!conn->responded)
        consumeBody(socket, conn, data);
}

bool HttpServer::parseHead(Connection &conn, const QByteArray &head)
{
    const QList<QByteArray> lines = head.split('\n');
    if (lines.isEmpty())
        return false;

    const QList<QByteArray> parts = lines.first().trimmed().split(' ');
    if (parts.size() < 2)
        return false;

    conn.method = QString::fromLatin1(parts[0]).toUpper();
    const QUrl url = QUrl::fromEncoded(parts[1]);
    conn.path = url.path();
    conn.query = QUrlQuery(url);

    for (int i = 1; i < lines.size(); ++i) {
        const QByteArray line = lines[i].trimmed();
        const int colon = line.indexOf(':');
        if (colon <= 0)
            continue;
        const QByteArray key = line.left(colon).trimmed().toLower();
        const QByteArray value = line.mid(colon + 1).trimmed();

        if (key == "content-length") {
            conn.contentLength = value.toLongLong();
        } else if (key == "user-agent") {
            conn.userAgent = QString::fromLatin1(value);
        } else if (key == "range") {
            // Phones need byte ranges to play and skip around in videos.
            const QString v = QString::fromLatin1(value);
            if (v.startsWith("bytes=")) {
                const QString spec = v.mid(6).split(',').first().trimmed();
                const int dash = spec.indexOf('-');
                if (dash >= 0) {
                    const QString a = spec.left(dash).trimmed();
                    const QString b = spec.mid(dash + 1).trimmed();
                    conn.hasRange = true;
                    conn.rangeStart = a.isEmpty() ? -1 : a.toLongLong();
                    conn.rangeEnd = b.isEmpty() ? -1 : b.toLongLong();
                }
            }
        }
    }
    return true;
}

// Returns true if the request needs a body to be read, false if it was
// already answered.
bool HttpServer::beginRequest(QTcpSocket *socket, const ConnPtr &conn)
{
    touchClient(socket, conn->userAgent);

    if (conn->method == "GET" && conn->path == "/") {
        respond(socket, conn, 200, "text/html; charset=utf-8", QByteArray(kWebPage));
        return false;
    }

    if (conn->method == "GET" && conn->path == "/api/info") {
        QJsonObject obj;
        obj["name"] = deviceName();
        respond(socket, conn, 200, "application/json; charset=utf-8",
                QJsonDocument(obj).toJson(QJsonDocument::Compact));
        return false;
    }

    if (conn->method == "GET" && conn->path == "/api/shared") {
        respond(socket, conn, 200, "application/json; charset=utf-8", sharedJson());
        return false;
    }

    if (conn->method == "GET" && conn->path.startsWith("/preview/")) {
        serveFile(socket, conn, true);
        return false;
    }

    if (conn->method == "GET" && conn->path.startsWith("/download/")) {
        serveFile(socket, conn, false);
        return false;
    }

    if (conn->method == "GET" && conn->path.startsWith("/assets/")) {
        serveAsset(socket, conn);
        return false;
    }

    if (conn->method == "POST" && conn->path == "/text") {
        if (conn->contentLength > kMaxTextBytes) {
            respond(socket, conn, 413, "text/plain", "Text too large");
            return false;
        }
        conn->kind = Kind::Text;
        return true;
    }

    if (conn->method == "POST" && conn->path == "/upload") {
        if (m_saveFolder.isEmpty()) {
            respond(socket, conn, 500, "text/plain", "No save folder");
            return false;
        }
        conn->fileName = safeFileName(conn->query.queryItemValue("name", QUrl::FullyDecoded));
        conn->savedPath = uniquePath(m_saveFolder, conn->fileName);
        conn->file = std::make_unique<QFile>(conn->savedPath);
        if (!conn->file->open(QIODevice::WriteOnly)) {
            conn->file.reset();
            emit errorOccurred(tr("Could not save a file into %1").arg(m_saveFolder));
            respond(socket, conn, 500, "text/plain", "Cannot write file");
            return false;
        }
        conn->kind = Kind::Upload;
        return true;
    }

    if (conn->method == "POST" && conn->path == "/cancel") {
        bool ok = false;
        const int cancelId = conn->query.queryItemValue("id").toInt(&ok);
        if (ok) {
            for (auto it = m_connections.begin(); it != m_connections.end(); ++it) {
                if (it.value() && it.key() && it.value()->kind == Kind::Upload) {
                    // We match by some identifier - use connection pointer address as ID
                    if (reinterpret_cast<quintptr>(it.value().get()) == static_cast<quintptr>(cancelId)) {
                        it.value()->cancelled = true;
                        it.key()->abort();
                        respond(socket, conn, 200, "application/json", "{\"ok\":true}");
                        return false;
                    }
                }
            }
        }
        respond(socket, conn, 404, "application/json", "{\"ok\":false}");
        return false;
    }

    respond(socket, conn, 404, "text/plain", "Not found");
    return false;
}

void HttpServer::consumeBody(QTcpSocket *socket, const ConnPtr &conn, const QByteArray &data)
{
    const qint64 remaining = conn->contentLength - conn->bodyRead;
    const qint64 take = qMin<qint64>(data.size(), remaining);

    if (take > 0) {
        if (conn->kind == Kind::Upload) {
            if (conn->cancelled) return;
            if (conn->file->write(data.constData(), take) != take) {
                conn->file->close();
                conn->file->remove();
                conn->file.reset();
                emit errorOccurred(tr("Disk write failed (is the disk full?)"));
                respond(socket, conn, 500, "text/plain", "Write failed");
                return;
            }
        } else {
            conn->textBody.append(data.constData(), static_cast<qsizetype>(take));
        }
        conn->bodyRead += take;
        if (conn->kind == Kind::Upload)
            emit uploadProgress(conn->fileName, conn->bodyRead, conn->contentLength);
    }

    if (conn->bodyRead >= conn->contentLength)
        finishRequest(socket, conn);
}

void HttpServer::finishRequest(QTcpSocket *socket, const ConnPtr &conn)
{
    if (conn->kind == Kind::Upload) {
        conn->file->close();
        conn->finished = true;
        if (!conn->cancelled)
            emit fileReceived(conn->savedPath, conn->bodyRead);
    } else {
        conn->finished = true;
        emit textReceived(QString::fromUtf8(conn->textBody));
    }
    respond(socket, conn, 200, "application/json", "{\"ok\":true}");
}

// The art (logo, cat, icons) is built into the program as Qt resources.
void HttpServer::serveAsset(QTcpSocket *socket, const ConnPtr &conn)
{
    const QString name = conn->path.mid(8); // 8 = length of "/assets/"
    static const QRegularExpression allowed(QStringLiteral("^[A-Za-z0-9._-]+$"));
    if (!allowed.match(name).hasMatch() || name.contains(QStringLiteral(".."))) {
        respond(socket, conn, 404, "text/plain", "Not found");
        return;
    }
    QFile file(QStringLiteral(":/assets/") + name);
    if (!file.open(QIODevice::ReadOnly)) {
        respond(socket, conn, 404, "text/plain", "Not found");
        return;
    }
    respond(socket, conn, 200, "image/png", file.readAll(), "max-age=3600");
}

// Sends a shared file to the phone. inlineMode = show it in the browser
// (preview), otherwise force a download. Supports byte ranges, which phones
// need for videos. The file is read in chunks (see pumpFile), so even a very
// large file uses very little memory.
void HttpServer::serveFile(QTcpSocket *socket, const ConnPtr &conn, bool inlineMode)
{
    bool ok = false;
    const int id = conn->path.section('/', -1).toInt(&ok);
    const SharedItem *item = nullptr;
    if (ok) {
        for (const SharedItem &candidate : std::as_const(m_shared)) {
            if (candidate.id == id && candidate.type == "file") {
                item = &candidate;
                break;
            }
        }
    }
    if (!item) {
        respond(socket, conn, 404, "text/plain", "Not found");
        return;
    }

    auto file = std::make_unique<QFile>(item->path);
    if (!file->open(QIODevice::ReadOnly)) {
        respond(socket, conn, 404, "text/plain", "File is no longer available");
        return;
    }

    const qint64 total = file->size();
    qint64 start = 0;
    qint64 end = total - 1;
    bool partial = false;

    if (conn->hasRange && total > 0) {
        if (conn->rangeStart >= 0) {
            start = conn->rangeStart;
            if (conn->rangeEnd >= 0)
                end = qMin(conn->rangeEnd, total - 1);
        } else if (conn->rangeEnd > 0) {
            start = qMax<qint64>(0, total - conn->rangeEnd); // "the last N bytes"
        }
        if (start > end || start >= total) {
            QByteArray bad = "HTTP/1.1 416 Range Not Satisfiable\r\n";
            bad += "Content-Range: bytes */" + QByteArray::number(total) + "\r\n";
            bad += "Content-Length: 0\r\nConnection: close\r\n\r\n";
            conn->responded = true;
            socket->write(bad);
            socket->disconnectFromHost();
            return;
        }
        partial = true;
    }

    const qint64 length = total > 0 ? end - start + 1 : 0;
    if (start > 0 && !file->seek(start)) {
        respond(socket, conn, 500, "text/plain", "Cannot read file");
        return;
    }

    QByteArray mime("application/octet-stream");
    if (inlineMode)
        mime = FileIcons::mimeForName(item->name);

    QByteArray head;
    if (partial)
        head = "HTTP/1.1 206 Partial Content\r\n";
    else
        head = "HTTP/1.1 200 OK\r\n";
    head += "Content-Type: " + mime + "\r\n";
    head += "Accept-Ranges: bytes\r\n";
    if (partial) {
        head += "Content-Range: bytes " + QByteArray::number(start) + "-" + QByteArray::number(end)
                + "/" + QByteArray::number(total) + "\r\n";
    }
    head += "Content-Length: " + QByteArray::number(length) + "\r\n";
    if (inlineMode) {
        head += "Content-Disposition: inline\r\n";
    } else {
        head += "Content-Disposition: attachment; filename*=UTF-8''"
                + QUrl::toPercentEncoding(item->name) + "\r\n";
    }
    head += "Cache-Control: no-store\r\n";
    head += "X-Content-Type-Options: nosniff\r\n";
    head += "Connection: close\r\n\r\n";

    conn->responded = true;
    socket->write(head);

    if (length == 0) {
        socket->disconnectFromHost();
        return;
    }
    conn->sendFile = std::move(file);
    conn->sendRemaining = length;
    pumpFile(socket);
}

// Keeps the socket's write buffer topped up without loading the whole file.
void HttpServer::pumpFile(QTcpSocket *socket)
{
    const ConnPtr conn = m_connections.value(socket);
    if (!conn || !conn->sendFile)
        return;

    constexpr qint64 kChunk = 64 * 1024;
    constexpr qint64 kHighWater = 512 * 1024;
    while (socket->bytesToWrite() < kHighWater && conn->sendRemaining > 0) {
        const QByteArray chunk = conn->sendFile->read(qMin<qint64>(kChunk, conn->sendRemaining));
        if (chunk.isEmpty()) {
            conn->sendRemaining = 0; // the file got shorter while sending
            break;
        }
        socket->write(chunk);
        conn->sendRemaining -= chunk.size();
    }
    if (conn->sendRemaining <= 0) {
        conn->sendFile.reset();
        socket->disconnectFromHost();
    }
}

void HttpServer::respond(QTcpSocket *socket, const ConnPtr &conn, int status,
                         const QByteArray &contentType, const QByteArray &body,
                         const QByteArray &cacheControl)
{
    conn->responded = true;
    QByteArray head = "HTTP/1.1 " + QByteArray::number(status) + ' ' + reasonPhrase(status) + "\r\n";
    head += "Content-Type: " + contentType + "\r\n";
    head += "Content-Length: " + QByteArray::number(body.size()) + "\r\n";
    head += "Cache-Control: " + cacheControl + "\r\n";
    head += "X-Content-Type-Options: nosniff\r\n";
    head += "Connection: close\r\n\r\n";
    socket->write(head);
    socket->write(body);
    socket->disconnectFromHost();
}
