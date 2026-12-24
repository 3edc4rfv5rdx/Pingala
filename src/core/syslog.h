#pragma once

#include "history.h"

#include <QByteArray>
#include <QString>

#include <optional>

namespace pingala {

constexpr int SYSLOG_PORT = 514;

struct SyslogServer
{
    QString host;
    int port = SYSLOG_PORT;
};

// "host" or "host:port"; nothing when it is neither.
std::optional<SyslogServer> parseSyslogServer(const QString &text);

// A line of the history as a syslog message of RFC 3164, facility local0,
// from the computer 'hostName'; in English whatever the language.
QByteArray syslogMessage(const HistoryEvent &event, const QString &hostName);
// One that only tries the way to the server.
QByteArray syslogTestMessage(const QDateTime &time, const QString &hostName);

} // namespace pingala
