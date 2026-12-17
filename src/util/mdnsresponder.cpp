#include "mdnsresponder.h"

#include <QNetworkAddressEntry>

namespace {

constexpr quint16 kMdnsPort = 5353;

QHostAddress mdnsGroup()
{
    return QHostAddress(QStringLiteral("224.0.0.251"));
}

// Reads a DNS name such as "dadrop.local". Returns false if the packet is
// broken or uses compression (phones' questions normally do not).
bool readName(const QByteArray &packet, int &pos, QString &name)
{
    name.clear();
    while (true) {
        if (pos >= packet.size())
            return false;
        const int len = static_cast<unsigned char>(packet[pos]);
        ++pos;
        if (len == 0)
            return true;
        if ((len & 0xC0) != 0 || pos + len > packet.size())
            return false;
        if (!name.isEmpty())
            name += QChar('.');
        name += QString::fromLatin1(packet.mid(pos, len));
        pos += len;
    }
}

} // namespace

MdnsResponder::MdnsResponder(QObject *parent)
    : QObject(parent)
{
}

bool MdnsResponder::isRunning() const { return m_running; }
QString MdnsResponder::hostName() const { return m_hostName; }

bool MdnsResponder::start(const QString &name)
{
    m_hostName = name.toLower() + QStringLiteral(".local");

    // ShareAddress lets us coexist with Windows' own mDNS service.
    if (!m_socket.bind(QHostAddress::AnyIPv4, kMdnsPort,
                       QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint))
        return false;

    connect(&m_socket, &QUdpSocket::readyRead, this, &MdnsResponder::onReadyRead);
    joinAllNetworks();

    // A hotspot or Wi-Fi joined later also needs to be listened to.
    m_rejoinTimer.setInterval(10000);
    connect(&m_rejoinTimer, &QTimer::timeout, this, &MdnsResponder::joinAllNetworks);
    m_rejoinTimer.start();

    m_running = true;
    return true;
}

void MdnsResponder::joinAllNetworks()
{
    const auto interfaces = QNetworkInterface::allInterfaces();
    for (const QNetworkInterface &iface : interfaces) {
        const auto flags = iface.flags();
        if ((flags & QNetworkInterface::IsUp) && (flags & QNetworkInterface::IsRunning)
            && (flags & QNetworkInterface::CanMulticast) && !(flags & QNetworkInterface::IsLoopBack))
            m_socket.joinMulticastGroup(mdnsGroup(), iface);
    }
}

void MdnsResponder::onReadyRead()
{
    while (m_socket.hasPendingDatagrams()) {
        QByteArray packet;
        packet.resize(static_cast<int>(m_socket.pendingDatagramSize()));
        QHostAddress sender;
        quint16 senderPort = 0;
        m_socket.readDatagram(packet.data(), packet.size(), &sender, &senderPort);
        handlePacket(packet, sender, senderPort);
    }
}

void MdnsResponder::handlePacket(const QByteArray &packet, const QHostAddress &sender, quint16 senderPort)
{
    if (packet.size() < 12)
        return;
    const auto byteAt = [&packet](int i) {
        return static_cast<int>(static_cast<unsigned char>(packet[i]));
    };

    const int id = (byteAt(0) << 8) | byteAt(1);
    const int flags = (byteAt(2) << 8) | byteAt(3);
    if (flags & 0x8000) // an answer from someone else, not a question
        return;

    const int questions = (byteAt(4) << 8) | byteAt(5);
    int pos = 12;
    for (int i = 0; i < questions; ++i) {
        QString name;
        if (!readName(packet, pos, name) || pos + 4 > packet.size())
            return;
        const int type = (byteAt(pos) << 8) | byteAt(pos + 1);
        pos += 4; // skip type and class

        const bool asksForUs = name.compare(m_hostName, Qt::CaseInsensitive) == 0;
        if (!asksForUs || (type != 1 && type != 255)) // 1 = address, 255 = anything
            continue;

        QHostAddress ip;
        QNetworkInterface iface;
        if (!findLocalAddress(sender, ip, iface))
            return;

        const bool legacyUnicast = senderPort != kMdnsPort;
        const QByteArray answer = buildAnswer(legacyUnicast ? id : 0, ip);
        if (legacyUnicast) {
            m_socket.writeDatagram(answer, sender, senderPort);
        } else {
            m_socket.setMulticastInterface(iface);
            m_socket.writeDatagram(answer, mdnsGroup(), kMdnsPort);
        }
        return;
    }
}

// Picks the laptop address that is on the same network as the device asking,
// so the answer is an address that device can actually reach.
bool MdnsResponder::findLocalAddress(const QHostAddress &peer, QHostAddress &ip,
                                     QNetworkInterface &iface) const
{
    const auto interfaces = QNetworkInterface::allInterfaces();
    for (const QNetworkInterface &candidate : interfaces) {
        const auto flags = candidate.flags();
        if (!(flags & QNetworkInterface::IsUp) || !(flags & QNetworkInterface::IsRunning)
            || (flags & QNetworkInterface::IsLoopBack))
            continue;
        const auto entries = candidate.addressEntries();
        for (const QNetworkAddressEntry &entry : entries) {
            if (entry.ip().protocol() != QAbstractSocket::IPv4Protocol)
                continue;
            if (peer.isInSubnet(entry.ip(), entry.prefixLength())) {
                ip = entry.ip();
                iface = candidate;
                return true;
            }
        }
    }
    return false;
}

QByteArray MdnsResponder::buildAnswer(quint16 id, const QHostAddress &ip) const
{
    QByteArray out;
    const auto put16 = [&out](quint16 v) {
        out.append(static_cast<char>(v >> 8));
        out.append(static_cast<char>(v & 0xFF));
    };

    put16(id);
    put16(0x8400);  // this is an answer, and we are the authority for the name
    put16(0);       // questions
    put16(1);       // answers
    put16(0);
    put16(0);

    const QStringList labels = m_hostName.split(QChar('.'));
    for (const QString &label : labels) {
        const QByteArray bytes = label.toLatin1();
        out.append(static_cast<char>(bytes.size()));
        out.append(bytes);
    }
    out.append(char(0));

    put16(1);       // type: address
    put16(0x8001);  // class: internet, replace older cached answers
    put16(0);
    put16(120);     // time to live: 120 seconds
    put16(4);       // address length

    const quint32 v4 = ip.toIPv4Address();
    out.append(static_cast<char>((v4 >> 24) & 0xFF));
    out.append(static_cast<char>((v4 >> 16) & 0xFF));
    out.append(static_cast<char>((v4 >> 8) & 0xFF));
    out.append(static_cast<char>(v4 & 0xFF));
    return out;
}
