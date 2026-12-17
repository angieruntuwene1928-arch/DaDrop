#include "netutil.h"

#include <QHostAddress>
#include <QNetworkAddressEntry>
#include <QNetworkInterface>

namespace NetUtil {

namespace {

// Skips adapters that phones can never reach (virtual machines, WSL, etc.).
bool isVirtualAdapter(const QString &name)
{
    const QString n = name.toLower();
    return n.contains("vethernet") || n.contains("vmware") || n.contains("virtualbox")
        || n.contains("vbox") || n.contains("loopback") || n.contains("bluetooth")
        || n.contains("docker");
}

} // namespace

QString bestLocalAddress()
{
    QString best;
    int bestScore = 0;

    const auto interfaces = QNetworkInterface::allInterfaces();
    for (const QNetworkInterface &iface : interfaces) {
        const auto flags = iface.flags();
        if (!(flags & QNetworkInterface::IsUp) || !(flags & QNetworkInterface::IsRunning)
            || (flags & QNetworkInterface::IsLoopBack))
            continue;
        if (isVirtualAdapter(iface.humanReadableName()))
            continue;

        const auto entries = iface.addressEntries();
        for (const QNetworkAddressEntry &entry : entries) {
            const QHostAddress ip = entry.ip();
            if (ip.protocol() != QAbstractSocket::IPv4Protocol)
                continue;

            const quint32 v = ip.toIPv4Address();
            int score = 0;
            if ((v >> 16) == 0xC0A8)       score = 3; // 192.168.x.x (home Wi-Fi, hotspots)
            else if ((v >> 24) == 10)      score = 2; // 10.x.x.x
            else if ((v >> 20) == 0xAC1)   score = 2; // 172.16-31.x.x (iPhone hotspot)

            if (score > bestScore) {
                bestScore = score;
                best = ip.toString();
            }
        }
    }
    return best;
}

} // namespace NetUtil
