#include "history.h"

#include "jsonio.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QTextStream>

#include <algorithm>
#include <array>
#include <tuple>
#include <utility>

namespace pingala {

namespace {

const char TIME_FORMAT[] = "yyyy-MM-dd HH:mm:ss";
const char MONTH_FORMAT[] = "yyyy-MM";
const char FILE_SUFFIX[] = ".csv";
const char FILE_PATTERN[] = R"(^(\d{4})-(\d{2})\.csv$)";

// The columns, in their order.
enum Column { TIME, EVENT, MAP, NODE, ADDRESS, FROM, TO, LASTED, COLUMN_COUNT };
const char HEADER[] = "time,event,map,node,address,from,to,lasted_s";

const char EVENT_STATE[] = "state";
const char EVENT_STARTED[] = "started";
const char EVENT_STOPPED[] = "stopped";

const std::array<std::pair<NodeState, const char *>, 7> STATE_CODES{{
    {NodeState::Unknown, "unknown"},
    {NodeState::NotChecked, "not-checked"},
    {NodeState::Up, "up"},
    {NodeState::Degraded, "poor"},
    {NodeState::Down, "down"},
    {NodeState::LikelyDown, "likely-down"},
    {NodeState::Unreachable, "unreachable"},
}};

QString eventCode(HistoryEvent::Kind kind)
{
    switch (kind) {
    case HistoryEvent::Kind::Started:
        return QLatin1String(EVENT_STARTED);
    case HistoryEvent::Kind::Stopped:
        return QLatin1String(EVENT_STOPPED);
    case HistoryEvent::Kind::State:
        break;
    }
    return QLatin1String(EVENT_STATE);
}

QStringList fieldsOf(const HistoryEvent &event)
{
    QStringList fields(COLUMN_COUNT);
    fields[TIME] = event.time.toString(QLatin1String(TIME_FORMAT));
    fields[EVENT] = eventCode(event.kind);
    if (event.kind == HistoryEvent::Kind::State) {
        fields[MAP] = event.map;
        fields[NODE] = event.node;
        fields[ADDRESS] = event.host;
        fields[FROM] = stateCode(event.from);
        fields[TO] = stateCode(event.to);
        if (event.lastedSeconds >= 0)
            fields[LASTED] = QString::number(event.lastedSeconds);
    }
    return fields;
}

// False when the fields make no event.
bool eventOf(const QStringList &fields, HistoryEvent &event)
{
    if (fields.size() != COLUMN_COUNT)
        return false;
    event = HistoryEvent();
    event.time = QDateTime::fromString(fields.at(TIME), QLatin1String(TIME_FORMAT));
    if (!event.time.isValid())
        return false;
    const QString &kind = fields.at(EVENT);
    if (kind == QLatin1String(EVENT_STARTED)) {
        event.kind = HistoryEvent::Kind::Started;
        return true;
    }
    if (kind == QLatin1String(EVENT_STOPPED)) {
        event.kind = HistoryEvent::Kind::Stopped;
        return true;
    }
    if (kind != QLatin1String(EVENT_STATE))
        return false;
    const std::optional<NodeState> from = stateFromCode(fields.at(FROM));
    const std::optional<NodeState> to = stateFromCode(fields.at(TO));
    if (!from || !to)
        return false;
    event.map = fields.at(MAP);
    event.node = fields.at(NODE);
    event.host = fields.at(ADDRESS);
    event.from = *from;
    event.to = *to;
    if (!fields.at(LASTED).isEmpty()) {
        bool ok = false;
        event.lastedSeconds = fields.at(LASTED).toLongLong(&ok);
        if (!ok || event.lastedSeconds < 0)
            return false;
    }
    return true;
}

bool isDown(NodeState state)
{
    return state == NodeState::Down || state == NodeState::LikelyDown;
}

HistoryEvent changeAt(const HistoryPlace &place, NodeState from, NodeState to,
                      const QDateTime &since, const QDateTime &now)
{
    HistoryEvent event;
    event.time = now;
    event.map = place.map;
    event.node = place.node;
    event.host = place.host;
    event.from = from;
    event.to = to;
    event.lastedSeconds = std::max<qint64>(0, since.secsTo(now));
    return event;
}

// The same order every time.
void sortByPlace(QList<HistoryEvent> &events)
{
    std::sort(events.begin(), events.end(), [](const HistoryEvent &a, const HistoryEvent &b) {
        return a.place() < b.place();
    });
}

QDate monthStart(const QDate &date)
{
    return QDate(date.year(), date.month(), 1);
}

} // namespace

bool operator==(const HistoryEvent &a, const HistoryEvent &b)
{
    return a.time == b.time && a.kind == b.kind && a.map == b.map && a.node == b.node
           && a.host == b.host && a.from == b.from && a.to == b.to
           && a.lastedSeconds == b.lastedSeconds;
}

bool operator==(const HistoryPlace &a, const HistoryPlace &b)
{
    return a.map == b.map && a.node == b.node && a.host == b.host;
}

bool operator<(const HistoryPlace &a, const HistoryPlace &b)
{
    return std::tie(a.map, a.node, a.host) < std::tie(b.map, b.node, b.host);
}

size_t qHash(const HistoryPlace &place, size_t seed)
{
    return qHashMulti(seed, place.map, place.node, place.host);
}

QString stateCode(NodeState state)
{
    for (const auto &[known, code] : STATE_CODES) {
        if (known == state)
            return QLatin1String(code);
    }
    return QString();
}

std::optional<NodeState> stateFromCode(const QString &code)
{
    for (const auto &[state, known] : STATE_CODES) {
        if (code == QLatin1String(known))
            return state;
    }
    return std::nullopt;
}

QString csvLine(const QStringList &fields)
{
    QStringList quoted;
    for (QString field : fields) {
        if (field.contains(QRegularExpression(QStringLiteral("[,\"\\r\\n]")))) {
            field.replace(QLatin1Char('"'), QLatin1String("\"\""));
            field = QLatin1Char('"') + field + QLatin1Char('"');
        }
        quoted.append(field);
    }
    return quoted.join(QLatin1Char(','));
}

bool parseCsvLine(const QString &line, QStringList &fields)
{
    fields.clear();
    QString field;
    bool quoted = false;
    for (qsizetype i = 0; i < line.size(); ++i) {
        const QChar c = line.at(i);
        if (quoted) {
            if (c != QLatin1Char('"'))
                field += c;
            else if (i + 1 < line.size() && line.at(i + 1) == QLatin1Char('"'))
                field += line.at(++i);
            else
                quoted = false;
        } else if (c == QLatin1Char('"')) {
            quoted = true;
        } else if (c == QLatin1Char(',')) {
            fields.append(field);
            field.clear();
        } else {
            field += c;
        }
    }
    fields.append(field);
    return !quoted;
}

QList<HistoryEvent> HistoryRecorder::update(const QHash<int, NodeState> &states,
                                            const QHash<int, HistoryPlace> &places,
                                            const QDateTime &now)
{
    // The ends come first: another node may take the place that is left.
    QList<HistoryEvent> ends;
    QList<HistoryEvent> changes;
    const auto endAt = [&ends, &now](const Seen &last) {
        ends.append(changeAt(last.place, last.state, NodeState::Unknown, last.since, now));
    };
    QHash<int, Seen> seen;
    for (auto it = states.cbegin(); it != states.cend(); ++it) {
        const HistoryPlace place = places.value(it.key());
        Seen current{it.value(), now, place};
        const auto before = m_seen.constFind(it.key());
        if (before != m_seen.cend()) {
            if (isDown(before->state) && !(before->place == place)) {
                endAt(*before);
                if (isDown(it.value()))
                    changes.append(changeAt(place, NodeState::Unknown, it.value(), now, now));
            } else if (before->state == it.value()) {
                current.since = before->since;
            } else {
                changes.append(changeAt(place, before->state, it.value(), before->since, now));
            }
        }
        seen.insert(it.key(), current);
    }
    for (auto it = m_seen.cbegin(); it != m_seen.cend(); ++it) {
        if (isDown(it->state) && !states.contains(it.key()))
            endAt(*it);
    }
    m_seen = seen;
    sortByPlace(ends);
    sortByPlace(changes);
    return ends + changes;
}

QList<NodeSummary> summarize(const QList<HistoryEvent> &events, const QDateTime &begin,
                             const QDateTime &end)
{
    QHash<HistoryPlace, NodeSummary> summaries;
    // Only what lies within the period counts.
    const auto addDown = [&](const HistoryPlace &key, const QDateTime &from, const QDateTime &to) {
        const qint64 seconds = std::max(from, begin).secsTo(std::min(to, end));
        if (seconds > 0)
            summaries[key].downSeconds += seconds;
    };
    // Of the nodes down now, since when; not known for those down before the
    // first of the events.
    QHash<HistoryPlace, QDateTime> downSince;
    const auto endAll = [&](const QDateTime &time) {
        for (auto it = downSince.cbegin(); it != downSince.cend(); ++it)
            addDown(it.key(), it.value(), time);
        downSince.clear();
    };
    QDateTime lastTime; // of the event before
    QDateTime lastStart; // of the program
    for (const HistoryEvent &event : events) {
        const QDateTime before = std::exchange(lastTime, event.time);
        if (event.kind != HistoryEvent::Kind::State) {
            // After a stop nothing is down any more. A start that finds
            // something down follows a crash.
            const bool stopped = event.kind == HistoryEvent::Kind::Stopped;
            endAll(stopped ? event.time : before);
            if (!stopped)
                lastStart = event.time;
            continue;
        }
        const HistoryPlace key = event.place();
        const bool wasDown = isDown(event.from);
        const bool nowDown = isDown(event.to);
        if (!wasDown && nowDown) {
            if (event.time >= begin && event.time < end)
                ++summaries[key].falls;
            downSince.insert(key, event.time);
        } else if (wasDown && !nowDown) {
            QDateTime since = downSince.take(key);
            if (!since.isValid() && event.lastedSeconds > 0) {
                since = event.time.addSecs(-event.lastedSeconds);
                // The time before a stop is counted already.
                if (lastStart.isValid())
                    since = std::max(since, lastStart);
            }
            if (since.isValid())
                addDown(key, since, event.time);
        }
    }
    endAll(end);

    QList<NodeSummary> list;
    for (auto it = summaries.begin(); it != summaries.end(); ++it) {
        it->place = it.key();
        list.append(*it);
    }
    std::sort(list.begin(), list.end(), [](const NodeSummary &a, const NodeSummary &b) {
        return std::tie(b.downSeconds, b.falls, a.place)
               < std::tie(a.downSeconds, a.falls, b.place);
    });
    return list;
}

QString HistoryFiles::pathFor(const QString &folder, const QDate &date)
{
    return QDir(folder).filePath(date.toString(QLatin1String(MONTH_FORMAT))
                                 + QLatin1String(FILE_SUFFIX));
}

bool HistoryFiles::append(const QString &folder, const HistoryEvent &event, QString &error)
{
    QDir().mkpath(folder); // if it fails, the file tells why
    const QString path = pathFor(folder, event.time.date());
    QFile file(path);
    if (!file.open(QIODevice::Append | QIODevice::Text)) {
        error = JsonFile::cannotWrite(path, file.errorString());
        return false;
    }
    QTextStream out(&file);
    if (file.size() == 0)
        out << HEADER << '\n';
    out << csvLine(fieldsOf(event)) << '\n';
    out.flush();
    if (file.error() != QFileDevice::NoError) {
        error = JsonFile::cannotWrite(path, file.errorString());
        return false;
    }
    return true;
}

QList<HistoryEvent> HistoryFiles::read(const QString &folder, const QDate &from, const QDate &to,
                                       QStringList &errors)
{
    QList<HistoryEvent> events;
    for (QDate month = monthStart(from); month <= to; month = month.addMonths(1)) {
        const QString path = pathFor(folder, month);
        QFile file(path);
        if (!file.exists())
            continue;
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            errors.append(JsonFile::cannotOpen(path, file.errorString()));
            continue;
        }
        QTextStream in(&file);
        int number = 0;
        while (!in.atEnd()) {
            const QString line = in.readLine();
            ++number;
            if (line.isEmpty() || (number == 1 && line == QLatin1String(HEADER)))
                continue;
            QStringList fields;
            HistoryEvent event;
            if (!parseCsvLine(line, fields) || !eventOf(fields, event)) {
                errors.append(withPlace(path + QLatin1Char(':') + QString::number(number),
                                        tr("not an event")));
                continue;
            }
            const QDate day = event.time.date();
            if (day >= from && day <= to)
                events.append(event);
        }
    }
    return events;
}

QDate HistoryFiles::oldestKept(const QDate &today)
{
    return monthStart(today).addMonths(-1);
}

void HistoryFiles::prune(const QString &folder, const QDate &today)
{
    const QDate oldest = oldestKept(today);
    static const QRegularExpression pattern{QLatin1String(FILE_PATTERN)};
    const QStringList names = QDir(folder).entryList(QDir::Files);
    for (const QString &name : names) {
        const QRegularExpressionMatch match = pattern.match(name);
        if (!match.hasMatch())
            continue;
        const QDate month(match.captured(1).toInt(), match.captured(2).toInt(), 1);
        if (month.isValid() && month < oldest)
            QFile::remove(QDir(folder).filePath(name));
    }
}

} // namespace pingala
