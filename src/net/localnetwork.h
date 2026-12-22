#pragma once

#include <QtGlobal>

class QHostInfo;

namespace pingala {

// Whether the network interface that packets to this IPv4 address leave
// through is connected. A pulled cable is seen here at once, while the system
// still takes packets for some seconds. True when it cannot be told.
bool isCarrierOn(quint32 address);

// The first IPv4 address a name was resolved to; 0 when there is none.
quint32 firstIpv4(const QHostInfo &info);

} // namespace pingala
