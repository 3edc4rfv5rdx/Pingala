#pragma once

#include <QtGlobal>

namespace pingala {

// Whether the network interface that packets to this IPv4 address leave
// through is connected. A pulled cable is seen here at once, while the system
// still takes packets for some seconds. True when it cannot be told.
bool isCarrierOn(quint32 address);

} // namespace pingala
