#include "statetext.h"

#include "statetracker.h"

namespace pingala {

namespace {

const qint64 SECONDS_PER_MINUTE = 60;
const qint64 MINUTES_PER_HOUR = 60;
const qint64 HOURS_PER_DAY = 24;

// Times shorter than this are shown with a decimal.
const double SHORT_TIME_MS = 10.0;

QString number(double ms)
{
    return QString::number(ms, 'f', ms < SHORT_TIME_MS ? 1 : 0);
}

} // namespace

QString StateText::name(NodeState state)
{
    switch (state) {
    case NodeState::Unknown:
        return tr("unknown");
    case NodeState::NotChecked:
        return tr("not checked");
    case NodeState::Up:
        return tr("up");
    case NodeState::Degraded:
        return tr("poor");
    case NodeState::Down:
        return tr("down");
    case NodeState::LikelyDown:
        return tr("likely down");
    case NodeState::Unreachable:
        return tr("unreachable");
    }
    return QString();
}

QString StateText::maintenance()
{
    return tr("maintenance");
}

QString StateText::noAlarm()
{
    return tr("no alarm");
}

QString StateText::roundTheClock()
{
    return tr("always pinged");
}

QString StateText::milliseconds(double ms)
{
    return tr("%1 ms").arg(number(ms));
}

QString StateText::duration(qint64 ms)
{
    const qint64 seconds = ms / MS_PER_SECOND;
    const qint64 minutes = seconds / SECONDS_PER_MINUTE;
    const qint64 hours = minutes / MINUTES_PER_HOUR;
    const qint64 days = hours / HOURS_PER_DAY;
    if (days > 0)
        return tr("%1 d %2 h").arg(days).arg(hours % HOURS_PER_DAY);
    if (hours > 0)
        return tr("%1 h %2 min").arg(hours).arg(minutes % MINUTES_PER_HOUR);
    if (minutes > 0)
        return tr("%1 min").arg(minutes);
    return tr("%1 s").arg(seconds);
}

QString StateText::losses(int percent)
{
    return tr("loss %1%").arg(percent);
}

QString StateText::reason(const QString &code)
{
    // The name of a node may hold anything: it is all the rest.
    const QLatin1String behind("behind=");
    if (code.startsWith(behind))
        return tr("behind %1").arg(code.mid(behind.size()));
    QStringList words;
    const QStringList parts = code.split(QLatin1Char(';'), Qt::SkipEmptyParts);
    for (const QString &part : parts) {
        const QString key = part.section(QLatin1Char('='), 0, 0);
        const int value = part.section(QLatin1Char('='), 1).toInt();
        if (key == QLatin1String("loss"))
            words.append(losses(value));
        else if (key == QLatin1String("rtt"))
            words.append(tr("RTT %1").arg(milliseconds(value)));
        else if (key == QLatin1String("misses"))
            words.append(tr("missed %1").arg(value));
        else if (key == QLatin1String("no-route"))
            words.append(tr("no route"));
        else if (key == QLatin1String("silent-behind"))
            words.append(tr("all behind silent"));
        else
            words.append(part);
    }
    return words.join(QLatin1String(", "));
}

QString StateText::times(double least, double average, double greatest)
{
    return tr("%1 ms").arg(number(least) + QLatin1String(" / ") + number(average)
                           + QLatin1String(" / ") + number(greatest));
}

} // namespace pingala
