#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QFile>
#include <QHash>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTcpServer>
#include <QTimer>
#include <QUrlQuery>
#include <memory>

class QTcpSocket;

// A small HTTP server built on QTcpServer. Uploads and downloads are streamed
// in chunks, so large files do not fill RAM, and all socket work is event
// driven so the window never freezes.
class HttpServer : public QObject
{
    Q_OBJECT
public:
    // Something the laptop shares so the phone page can show or download it.
    struct SharedItem {
        int id = 0;
        QString type;   // "file" or "text"
        QString name;   // file name (files only)
        QString path;   // full path (files only)
        QString text;   // the text (text only)
        qint64 size = 0;
    };

    explicit HttpServer(QObject *parent = nullptr);

    bool start(quint16 port);
    void stop();
    bool isRunning() const;
    quint16 port() const;

    void setSaveFolder(const QString &folder);
    QString saveFolder() const;

    // Laptop -> phone. Add functions return the new item id, or -1 on failure.
    int addSharedFile(const QString &path);
    int addSharedText(const QString &text);
    void removeShared(int id);
    void clearShared();
    QList<SharedItem> sharedItems() const;

    // Name shown on the phone ("Connected to ...").
    QString deviceName() const;
    int connectedClients() const;

signals:
    void textReceived(const QString &text);
    void fileReceived(const QString &path, qint64 size);
    void uploadProgress(const QString &name, qint64 done, qint64 total);
    void errorOccurred(const QString &message);
    void connectedClientsChanged(const QStringList &devices);

private:
    enum class Kind { None, Text, Upload };

    struct Connection {
        QByteArray buffer;
        bool headersDone = false;
        bool responded = false;
        bool finished = false;
        Kind kind = Kind::None;
        QString method;
        QString path;
        QString userAgent;
        QUrlQuery query;
        bool hasRange = false;
        qint64 rangeStart = -1;
        qint64 rangeEnd = -1;
        qint64 contentLength = 0;
        qint64 bodyRead = 0;
        std::unique_ptr<QFile> file;      // upload destination
        std::unique_ptr<QFile> sendFile;  // download / preview source
        qint64 sendRemaining = 0;
        QString fileName;
        QString savedPath;
        QByteArray textBody;
        bool cancelled = false;
    };
    using ConnPtr = std::shared_ptr<Connection>;

    void onNewConnection();
    void onReadyRead(QTcpSocket *socket);
    void closeConnection(QTcpSocket *socket);
    bool parseHead(Connection &conn, const QByteArray &head);
    bool beginRequest(QTcpSocket *socket, const ConnPtr &conn);
    void consumeBody(QTcpSocket *socket, const ConnPtr &conn, const QByteArray &data);
    void finishRequest(QTcpSocket *socket, const ConnPtr &conn);
    void serveFile(QTcpSocket *socket, const ConnPtr &conn, bool inlineMode);
    void serveAsset(QTcpSocket *socket, const ConnPtr &conn);
    void pumpFile(QTcpSocket *socket);
    void touchClient(QTcpSocket *socket, const QString &userAgent);
    void updateClientCount();
    QByteArray sharedJson() const;
    void respond(QTcpSocket *socket, const ConnPtr &conn, int status,
                 const QByteArray &contentType, const QByteArray &body,
                 const QByteArray &cacheControl = "no-store");

    QTcpServer m_server;
    QHash<QTcpSocket *, ConnPtr> m_connections;
    QString m_saveFolder;
    QList<SharedItem> m_shared;
    int m_nextId = 1;
    QString m_session;

    QHash<QString, QDateTime> m_lastSeen;
    QHash<QString, QString> m_labels;
    QStringList m_deviceList;
    QTimer m_presenceTimer;
    int m_clientCount = 0;
};
