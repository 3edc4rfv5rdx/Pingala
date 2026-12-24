#include "syslog.h"

#include "networkmap.h"

#include <QLocale>

namespace pingala {

namespace {

const int FACILITY_LOCAL0 = 16;
// The severities of syslog used here.
const int ERROR_SEVERITY = 3;
const int WARNING_SEVERITY = 4;
const int NOTICE_SEVERITY = 5;
const int INFO_SEVERITY = 6;

int severityOf(const HistoryEvent &event)
{
    if (event.kind != HistoryEvent::Kind::State)
        return INFO_SEVERITY;
    switch (event.to) {
    case NodeState::Down:
    case NodeState::LikelyDown:
        return ERROR_SEVERITY;
    case NodeState::Degraded:
    case NodeState::Unreachable:
        return WARNING_SEVERITY;
    default:
        return NOTICE_SEVERITY;
    }
}

QString textOf(const HistoryEvent &event)
{
    if (event.kind == HistoryEvent::Kind::Started)
        return QStringLiteral("program started");
    if (event.kind == HistoryEvent::Kind::Stopped)
        return QStringLiteral("program stopped");
    QString text = event.map + QLatin1Char('/') + event.node;
    if (!event.host.isEmpty())
        text += QLatin1Char(' ') + event.host;
    text += QLatin1String(": ") + stateCode(event.from) + QLatin1String(" -> ")
            + stateCode(event.to);
    if (event.lastedSeconds >= 0)
        text += QStringLiteral(" after %1 s").arg(event.lastedSeconds);
    return text;
}

QByteArray framed(int severity, const QDateTime &time, const QString &hostName,
                  const QString &text)
{
    // The day of the month takes two places, the first one blank before 10.
    const QString stamp = QLocale::c().toString(time.date(), QStringLiteral("MMM"))
                          + QStringLiteral(" %1 ").arg(time.date().day(), 2)
                          + time.time().toString(QStringLiteral("HH:mm:ss"));
    const int priority = FACILITY_LOCAL0 * 8 + severity;
    return QStringLiteral("<%1>%2 %3 pingala: %4")
        .arg(QString::number(priority), stamp, hostName, text)
        .toUtf8();
}

} // namespace

bool SyslogFilter::passes(const HistoryEvent &event)
{
    if (event.kind != HistoryEvent::Kind::State)
        return true;
    const auto unknown = [](NodeState state) {
        return state == NodeState::Unknown || state == NodeState::NotChecked;
    };
    if (event.to == NodeState::Down || event.to == NodeState::LikelyDown) {
        m_down.insert(event.place());
        return true;
    }
    if (unknown(event.to))
        return !unknown(event.from) && event.from != NodeState::Up;
    const bool wasDown = m_down.remove(event.place());
    return wasDown || !(unknown(event.from) && event.to == NodeState::Up);
}

std::optional<SyslogServer> parseSyslogServer(const QString &text)
{
    SyslogServer server;
    server.host = text.trimmed();
    const qsizetype colon = server.host.indexOf(QLatin1Char(':'));
    if (colon >= 0) {
        bool ok = false;
        server.port = server.host.mid(colon + 1).toInt(&ok);
        if (!ok || server.port < 1 || server.port > 65535)
            return std::nullopt;
        server.host.truncate(colon);
    }
    if (!isHost(server.host))
        return std::nullopt;
    return server;
}

QByteArray syslogMessage(const HistoryEvent &event, const QString &hostName)
{
    return framed(severityOf(event), event.time, hostName, textOf(event));
}

QByteArray syslogTestMessage(const QDateTime &time, const QString &hostName)
{
    return framed(INFO_SEVERITY, time, hostName, QStringLiteral("test"));
}

} // namespace pingala
