#pragma once

#include "history.h"

#include <QByteArray>
#include <QSet>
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

// Holds back the lines that only tell that a node, not known of until now,
// is well, or that one which was well is not known of any more: the program
// has started, or rests, and there would be a line for every node.
class SyslogFilter
{
public:
    // Whether the line is to be sent; to be asked of every line, in order.
    bool passes(const HistoryEvent &event);

private:
    // Sent as down, and not as up since.
    QSet<HistoryPlace> m_down;
};

// A line of the history as a syslog message of RFC 3164, facility local0,
// from the computer 'hostName'; in English whatever the language.
QByteArray syslogMessage(const HistoryEvent &event, const QString &hostName);
// One that only tries the way to the server.
QByteArray syslogTestMessage(const QDateTime &time, const QString &hostName);

} // namespace pingala
