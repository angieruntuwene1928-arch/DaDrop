#pragma once

#include <QHostAddress>
#include <QNetworkInterface>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QUdpSocket>

// Answers local name lookups such as "dadrop.local" (mDNS), so phones can open
// a short name instead of numbers. Needs no internet and no router setup.
class MdnsResponder : public QObject
{
    Q_OBJECT
public:
    explicit MdnsResponder(QObject *parent = nullptr);

    bool start(const QString &name); // name without ".local", for example "dadrop"
    bool isRunning() const;
    QString hostName() const;        // for example "dadrop.local"

private:
    void joinAllNetworks();
    void onReadyRead();
    void handlePacket(const QByteArray &packet, const QHostAddress &sender, quint16 senderPort);
    bool findLocalAddress(const QHostAddress &peer, QHostAddress &ip, QNetworkInterface &iface) const;
    QByteArray buildAnswer(quint16 id, const QHostAddress &ip) const;

    QUdpSocket m_socket;
    QTimer m_rejoinTimer;
    QString m_hostName;
    bool m_running = false;
};
