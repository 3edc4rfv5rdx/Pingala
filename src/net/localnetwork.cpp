#include "localnetwork.h"

#include <QHostAddress>
#include <QNetworkInterface>
#include <QUdpSocket>

namespace pingala {

namespace {

// Nothing is sent there: connecting a UDP socket only picks the route.
const quint16 ANY_PORT = 9;

} // namespace

bool isCarrierOn(quint32 address)
{
    QUdpSocket socket;
    socket.connectToHost(QHostAddress(address), ANY_PORT);
    const QHostAddress local = socket.localAddress();
    if (local.isNull())
        return true;
    const QList<QNetworkInterface> ports = QNetworkInterface::allInterfaces();
    for (const QNetworkInterface &port : ports) {
        const QList<QNetworkAddressEntry> entries = port.addressEntries();
        for (const QNetworkAddressEntry &entry : entries) {
            if (entry.ip() == local)
                return port.flags().testFlag(QNetworkInterface::IsRunning);
        }
    }
    return true;
}

} // namespace pingala
