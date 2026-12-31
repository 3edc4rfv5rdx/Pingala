#include "history.h"
#include "syslog.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

using namespace pingala;

namespace {

HistoryEvent change(const QDateTime &time, const QString &node, NodeState from, NodeState to,
                    qint64 lasted)
{
    HistoryEvent event;
    event.time = time;
    event.map = QStringLiteral("Main");
    event.node = node;
    event.host = QStringLiteral("10.0.0.1");
    event.from = from;
    event.to = to;
    event.lastedSeconds = lasted;
    return event;
}

HistoryEvent program(const QDateTime &time, HistoryEvent::Kind kind)
{
    HistoryEvent event;
    event.time = time;
    event.kind = kind;
    return event;
}

} // namespace

class TestHistory : public QObject
{
    Q_OBJECT

private slots:
    void syslogServerIsRead()
    {
        QCOMPARE(parseSyslogServer(QStringLiteral("10.0.0.1"))->port, SYSLOG_PORT);
        QCOMPARE(parseSyslogServer(QStringLiteral("log.lan:1514"))->port, 1514);
        QCOMPARE(parseSyslogServer(QStringLiteral("log.lan:1514"))->host,
                 QStringLiteral("log.lan"));
        QVERIFY(!parseSyslogServer(QStringLiteral("log.lan:0")));
        QVERIFY(!parseSyslogServer(QStringLiteral("10.0.0")));
    }

    void syslogTestMessageIsOfTheDay()
    {
        QCOMPARE(syslogTestMessage(QDateTime(QDate(2026, 12, 24), QTime(1, 2, 3)),
                                   QStringLiteral("pc")),
                 QByteArray("<134>Dec 24 01:02:03 pc pingala: test"));
    }

    void syslogMessageOfAFall()
    {
        HistoryEvent event;
        event.time = QDateTime(QDate(2026, 12, 5), QTime(9, 8, 7));
        event.map = QStringLiteral("Main");
        event.node = QStringLiteral("SW");
        event.host = QStringLiteral("10.0.0.1");
        event.from = NodeState::Up;
        event.to = NodeState::Down;
        event.lastedSeconds = 60;
        QCOMPARE(syslogMessage(event, QStringLiteral("pc")),
                 QByteArray("<131>Dec  5 09:08:07 pc pingala: Main/SW 10.0.0.1: up -> down "
                            "after 60 s"));
    }

    void syslogSkipsWhatIsOnlyWellOrNotKnown()
    {
        const QDateTime time(QDate(2026, 12, 24), QTime(9, 0));
        const auto line = [&time](NodeState from, NodeState to) {
            return change(time, QStringLiteral("SW"), from, to, 0);
        };
        SyslogFilter filter;
        QVERIFY(!filter.passes(line(NodeState::Unknown, NodeState::Up)));
        QVERIFY(!filter.passes(line(NodeState::Up, NodeState::Unknown)));
        QVERIFY(filter.passes(line(NodeState::Unknown, NodeState::Down)));
        // What was told to be down is told to work again.
        QVERIFY(filter.passes(line(NodeState::Down, NodeState::Unknown)));
        QVERIFY(filter.passes(line(NodeState::Unknown, NodeState::Up)));
        QVERIFY(filter.passes(line(NodeState::Up, NodeState::Degraded)));
    }

    void quotesCsv()
    {
        const QStringList fields{QStringLiteral("plain"), QStringLiteral("a, b"),
                                 QStringLiteral("say \"hi\""), QString()};
        const QString line = csvLine(fields);
        QCOMPARE(line, QStringLiteral("plain,\"a, b\",\"say \"\"hi\"\"\","));
        QStringList back;
        QVERIFY(parseCsvLine(line, back));
        QCOMPARE(back, fields);
        QVERIFY(!parseCsvLine(QStringLiteral("\"open,"), back));
    }

    void namesStates()
    {
        for (NodeState state : {NodeState::Unknown, NodeState::NotChecked, NodeState::Up,
                                NodeState::Degraded, NodeState::Down, NodeState::LikelyDown,
                                NodeState::Unreachable})
            QCOMPARE(stateFromCode(stateCode(state)), std::optional<NodeState>(state));
        QVERIFY(!stateFromCode(QStringLiteral("sleeping")));
    }

    void writesAndReadsDays()
    {
        QTemporaryDir temporary;
        const QString folder = QDir(temporary.path()).filePath(QStringLiteral("history"));
        const QDateTime november(QDate(2026, 11, 30), QTime(23, 59, 59));
        const QDateTime december(QDate(2026, 12, 1), QTime(8, 0));
        const QList<HistoryEvent> written{
            program(november, HistoryEvent::Kind::Started),
            change(november, QStringLiteral("SW, 2 floor"), NodeState::Unknown, NodeState::Up, -1),
            change(december, QStringLiteral("SW, 2 floor"), NodeState::Up, NodeState::Down, 28801),
            program(december.addSecs(60), HistoryEvent::Kind::Stopped),
        };
        QString error;
        for (const HistoryEvent &event : written)
            QVERIFY2(HistoryFiles::append(folder, event, error), qPrintable(error));
        QVERIFY(QFile::exists(QDir(folder).filePath(QStringLiteral("2026-11-30.csv"))));
        QFile file(HistoryFiles::pathFor(folder, december.date()));
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        QCOMPARE(file.readLine().trimmed(), QByteArray("time,event,map,node,address,from,to,lasted_s,reason"));
        QCOMPARE(file.readLine().trimmed(),
                 QByteArray("2026-12-01 08:00:00,state,Main,\"SW, 2 floor\",10.0.0.1,up,down,28801,"));

        QStringList errors;
        QCOMPARE(HistoryFiles::read(folder, november.date(), december.date(), errors), written);
        QVERIFY(errors.isEmpty());
        // Only the days asked for.
        QCOMPARE(HistoryFiles::read(folder, december.date(), december.date(), errors),
                 written.mid(2));

        // A line spoilt by hand is told and passed over.
        QFile spoilt(HistoryFiles::pathFor(folder, december.date()));
        QVERIFY(spoilt.open(QIODevice::Append | QIODevice::Text));
        spoilt.write("2026-12-02 10:00:00,state,Main,SW,,up,sleeping,5\n");
        spoilt.close();
        QCOMPARE(HistoryFiles::read(folder, december.date(), december.date(), errors).size(), 2);
        QCOMPARE(errors.size(), 1);
        QVERIFY(errors.first().contains(QStringLiteral("2026-12-01.csv:4")));
    }

    void recordsChanges()
    {
        HistoryRecorder recorder;
        const QDateTime start(QDate(2026, 12, 21), QTime(9, 0));
        const QHash<int, HistoryPlace> places{
            {1, {QStringLiteral("Main"), QStringLiteral("Core"), QStringLiteral("10.0.0.1")}},
            {2, {QStringLiteral("Office"), QStringLiteral("SW"), QStringLiteral("10.0.1.2")}}};
        QHash<int, NodeState> states{{1, NodeState::Unknown}, {2, NodeState::Unknown}};
        QVERIFY(recorder.update(states, places, start).isEmpty()); // seen first
        QVERIFY(recorder.update(states, places, start.addSecs(5)).isEmpty());

        states = {{1, NodeState::Up}, {2, NodeState::Down}};
        QList<HistoryEvent> events = recorder.update(states, places, start.addSecs(10));
        QCOMPARE(events.size(), 2);
        QCOMPARE(events.at(0).node, QStringLiteral("Core"));
        QCOMPARE(events.at(0).from, NodeState::Unknown);
        QCOMPARE(events.at(0).to, NodeState::Up);
        QCOMPARE(events.at(0).lastedSeconds, 10);
        QCOMPARE(events.at(1).map, QStringLiteral("Office"));
        QCOMPARE(events.at(1).host, QStringLiteral("10.0.1.2"));

        states.insert(2, NodeState::Up);
        events = recorder.update(states, places, start.addSecs(70));
        QCOMPARE(events.size(), 1);
        QCOMPARE(events.first().from, NodeState::Down);
        QCOMPARE(events.first().lastedSeconds, 60); // down for so long

        // Gone and back: seen anew, with no change.
        states.remove(2);
        QVERIFY(recorder.update(states, places, start.addSecs(80)).isEmpty());
        states.insert(2, NodeState::Down);
        QVERIFY(recorder.update(states, places, start.addSecs(90)).isEmpty());
    }

    void endsDownOfNodesNoLongerWatched()
    {
        HistoryRecorder recorder;
        const QDateTime start(QDate(2026, 12, 21), QTime(9, 0));
        QHash<int, HistoryPlace> places{
            {1, {QStringLiteral("Main"), QStringLiteral("A"), QStringLiteral("10.0.0.1")}},
            {2, {QStringLiteral("Main"), QStringLiteral("B"), QStringLiteral("10.0.0.2")}},
            {3, {QStringLiteral("Main"), QStringLiteral("C"), QStringLiteral("10.0.0.3")}}};
        QHash<int, NodeState> states{
            {1, NodeState::Up}, {2, NodeState::Up}, {3, NodeState::Up}};
        QList<HistoryEvent> all = recorder.update(states, places, start);
        states = {{1, NodeState::Down}, {2, NodeState::Down}, {3, NodeState::Up}};
        all += recorder.update(states, places, start.addSecs(10));
        QCOMPARE(all.size(), 2);

        // The first is deleted, the second renamed; the third, which works,
        // is renamed with nothing to tell.
        states.remove(1);
        places.remove(1);
        places[2].node = QStringLiteral("B2");
        places[3].node = QStringLiteral("C2");
        const QList<HistoryEvent> events = recorder.update(states, places, start.addSecs(70));
        QCOMPARE(events.size(), 3);
        QCOMPARE(events.at(0).node, QStringLiteral("A"));
        QCOMPARE(events.at(0).to, NodeState::Unknown);
        QCOMPARE(events.at(0).lastedSeconds, 60);
        QCOMPARE(events.at(1).node, QStringLiteral("B"));
        QCOMPARE(events.at(1).to, NodeState::Unknown);
        QCOMPARE(events.at(2).node, QStringLiteral("B2"));
        QCOMPARE(events.at(2).from, NodeState::Unknown);
        QCOMPARE(events.at(2).to, NodeState::Down);
        all += events;
        states.insert(2, NodeState::Up);
        all += recorder.update(states, places, start.addSecs(100));

        const QList<NodeSummary> summaries = summarize(all, start, start.addSecs(1000));
        QCOMPARE(summaries.size(), 3);
        QCOMPARE(summaries.at(0).place.node, QStringLiteral("A"));
        QCOMPARE(summaries.at(0).downSeconds, 60);
        QCOMPARE(summaries.at(1).place.node, QStringLiteral("B"));
        QCOMPARE(summaries.at(1).downSeconds, 60);
        QCOMPARE(summaries.at(2).place.node, QStringLiteral("B2"));
        QCOMPARE(summaries.at(2).downSeconds, 30);
    }

    void tellsNodesOfOneNameApart()
    {
        const QDateTime ten(QDate(2026, 12, 21), QTime(10, 0));
        const QString first = QStringLiteral("10.0.0.1");
        const QString second = QStringLiteral("10.0.0.2");
        const auto wan = [&ten](const QString &host, int minute, NodeState from, NodeState to) {
            HistoryEvent event =
                change(ten.addSecs(minute * 60), QStringLiteral("WAN"), from, to, 60);
            event.host = host;
            return event;
        };
        const QList<HistoryEvent> events{
            wan(first, 0, NodeState::Up, NodeState::Down),
            wan(second, 0, NodeState::Up, NodeState::Down),
            wan(first, 5, NodeState::Down, NodeState::Up),
            wan(second, 120, NodeState::Down, NodeState::Up),
        };
        const QList<NodeSummary> summaries = summarize(events, ten, ten.addDays(1));
        QCOMPARE(summaries.size(), 2);
        QCOMPARE(summaries.at(0).place.host, second);
        QCOMPARE(summaries.at(0).falls, 1);
        QCOMPARE(summaries.at(0).downSeconds, 120 * 60);
        QCOMPARE(summaries.at(1).place.host, first);
        QCOMPARE(summaries.at(1).falls, 1);
        QCOMPARE(summaries.at(1).downSeconds, 5 * 60);
    }

    void endsDownAtCrash()
    {
        const QDateTime nine(QDate(2026, 12, 21), QTime(9, 0));
        const QString a = QStringLiteral("A");
        const QString b = QStringLiteral("B");
        const QList<HistoryEvent> events{
            change(nine, a, NodeState::Up, NodeState::Down, 10),
            change(nine.addSecs(10), b, NodeState::Up, NodeState::Down, 10),
            change(nine.addSecs(60), QStringLiteral("C"), NodeState::Up, NodeState::Degraded, 10),
            program(nine.addSecs(500), HistoryEvent::Kind::Started), // no stop before
            change(nine.addSecs(510), a, NodeState::Unknown, NodeState::Up, 10),
            change(nine.addSecs(510), b, NodeState::Unknown, NodeState::Down, 10),
            change(nine.addSecs(540), b, NodeState::Down, NodeState::Up, 30),
        };
        const QList<NodeSummary> summaries = summarize(events, nine, nine.addSecs(1000));
        QCOMPARE(summaries.size(), 2);
        QCOMPARE(summaries.at(0).place.node, b);
        QCOMPARE(summaries.at(0).downSeconds, 50 + 30);
        QCOMPARE(summaries.at(1).place.node, a);
        QCOMPARE(summaries.at(1).downSeconds, 60);
    }

    void sumsUpNodes()
    {
        const QDateTime nine(QDate(2026, 12, 21), QTime(9, 0));
        const QString a = QStringLiteral("A");
        const QString b = QStringLiteral("B");
        const QList<HistoryEvent> events{
            // Down before the events began, for an hour by then.
            change(nine, b, NodeState::Down, NodeState::Up, 3600),
            change(nine.addSecs(60), a, NodeState::Up, NodeState::Down, 10),
            change(nine.addSecs(90), a, NodeState::Down, NodeState::LikelyDown, 30),
            change(nine.addSecs(120), a, NodeState::LikelyDown, NodeState::Up, 30),
            change(nine.addSecs(200), a, NodeState::Up, NodeState::Down, 80),
            // The program stops: what is down then is not known any longer.
            program(nine.addSecs(260), HistoryEvent::Kind::Stopped),
            program(nine.addSecs(900), HistoryEvent::Kind::Started),
            change(nine.addSecs(910), a, NodeState::Unknown, NodeState::Down, 10),
            change(nine.addSecs(915), b, NodeState::Up, NodeState::Degraded, 10),
        };
        const QList<NodeSummary> summaries =
            summarize(events, nine.addSecs(-7200), nine.addSecs(1000));
        QCOMPARE(summaries.size(), 2);
        QCOMPARE(summaries.at(0).place.node, b); // the longest down first
        QCOMPARE(summaries.at(0).falls, 0);
        QCOMPARE(summaries.at(0).downSeconds, 3600);
        QCOMPARE(summaries.at(1).place.node, a);
        QCOMPARE(summaries.at(1).falls, 3);
        QCOMPARE(summaries.at(1).downSeconds, 60 + 60 + 90); // still down at the end
        // Of the hour of the other one only what lies within the period.
        const QList<NodeSummary> later =
            summarize(events, nine.addSecs(-600), nine.addSecs(1000));
        QCOMPARE(later.size(), 2);
        QCOMPARE(later.at(0).downSeconds, 600);
        QCOMPARE(later.at(1).downSeconds, 60 + 60 + 90);
    }

    void countsOnlyWithinPeriod()
    {
        const QDateTime midnight(QDate(2026, 12, 21), QTime(0, 0));
        const QString a = QStringLiteral("A");
        const QString b = QStringLiteral("B");
        const QString c = QStringLiteral("C");
        const QList<HistoryEvent> events{
            change(midnight.addDays(-3), b, NodeState::Up, NodeState::Down, 10),
            change(midnight.addDays(-2), c, NodeState::Up, NodeState::Down, 10),
            change(midnight.addDays(-2).addSecs(60), c, NodeState::Down, NodeState::Up, 60),
            change(midnight.addDays(-1), a, NodeState::Up, NodeState::Down, 10),
            change(midnight.addSecs(8 * 3600), b, NodeState::Down, NodeState::Up,
                   (3 * 24 + 8) * 3600),
        };
        const QList<NodeSummary> summaries = summarize(events, midnight, midnight.addDays(1));
        QCOMPARE(summaries.size(), 2); // the third was well again before
        QCOMPARE(summaries.at(0).place.node, a);
        QCOMPARE(summaries.at(0).falls, 0);
        QCOMPARE(summaries.at(0).downSeconds, 24 * 3600);
        QCOMPARE(summaries.at(1).place.node, b);
        QCOMPARE(summaries.at(1).falls, 0);
        QCOMPARE(summaries.at(1).downSeconds, 8 * 3600);
    }

    void knowsOfCrashInPeriodBefore()
    {
        const QDateTime midnight(QDate(2026, 12, 21), QTime(0, 0));
        const QString a = QStringLiteral("A");
        const QString b = QStringLiteral("B");
        const QDateTime evening = midnight.addSecs(-4 * 3600);
        const QList<HistoryEvent> events{
            change(evening, a, NodeState::Up, NodeState::Down, 10),
            change(evening.addSecs(600), b, NodeState::Up, NodeState::Degraded, 10),
            program(midnight.addSecs(3600), HistoryEvent::Kind::Started), // no stop before
            change(midnight.addSecs(3610), b, NodeState::Unknown, NodeState::Down, 10),
        };
        const QList<NodeSummary> summaries = summarize(events, midnight.addDays(-1), midnight);
        QCOMPARE(summaries.size(), 1); // the other one fell after the period
        QCOMPARE(summaries.at(0).place.node, a);
        QCOMPARE(summaries.at(0).falls, 1);
        QCOMPARE(summaries.at(0).downSeconds, 600);
    }

    void countsTimeBeforeStopOnce()
    {
        const QDateTime nine(QDate(2026, 12, 21), QTime(9, 0));
        const QString a = QStringLiteral("A");
        // The program could not be restarted and goes on.
        const QList<HistoryEvent> events{
            change(nine, a, NodeState::Up, NodeState::Down, 10),
            program(nine.addSecs(60), HistoryEvent::Kind::Stopped),
            program(nine.addSecs(61), HistoryEvent::Kind::Started),
            change(nine.addSecs(100), a, NodeState::Down, NodeState::Up, 100),
        };
        const QList<NodeSummary> summaries = summarize(events, nine, nine.addSecs(1000));
        QCOMPARE(summaries.size(), 1);
        QCOMPARE(summaries.at(0).downSeconds, 60 + 39);
    }

    void keepsReasons()
    {
        QTemporaryDir temporary;
        const QDateTime time(QDate(2026, 12, 29), QTime(9, 0));
        HistoryEvent event = change(time, QStringLiteral("SW"), NodeState::Up,
                                    NodeState::Degraded, 60);
        event.reason = reasonCode({15, 142}, QString());
        QCOMPARE(event.reason, QStringLiteral("loss=15;rtt=142"));
        QString error;
        QVERIFY2(HistoryFiles::append(temporary.path(), event, error), qPrintable(error));
        // A line written before there was a reason.
        QFile file(HistoryFiles::pathFor(temporary.path(), time.date()));
        QVERIFY(file.open(QIODevice::Append | QIODevice::Text));
        file.write("2026-12-29 09:01:00,state,Main,SW,10.0.0.1,poor,up,60\n");
        file.close();
        QStringList errors;
        const QList<HistoryEvent> events =
            HistoryFiles::read(temporary.path(), time.date(), time.date(), errors);
        QVERIFY(errors.isEmpty());
        QCOMPARE(events.size(), 2);
        QCOMPARE(events.first(), event);
        QVERIFY(events.last().reason.isEmpty());
    }

    void readsMonthsWrittenBefore()
    {
        QTemporaryDir temporary;
        const QDir folder(temporary.path());
        QFile month(folder.filePath(QStringLiteral("2026-12.csv")));
        QVERIFY(month.open(QIODevice::WriteOnly | QIODevice::Text));
        month.write("time,event,map,node,address,from,to,lasted_s\n"
                    "2026-12-01 09:00:00,started,,,,,,\n"
                    "2026-12-22 09:00:00,stopped,,,,,,\n");
        month.close();
        const QDate first(2026, 12, 1);
        const QDate last(2026, 12, 22);
        // The new version starts on the same day.
        QString error;
        const HistoryEvent started =
            program(QDateTime(last, QTime(9, 5)), HistoryEvent::Kind::Started);
        QVERIFY2(HistoryFiles::append(folder.path(), started, error), qPrintable(error));
        QStringList errors;
        QList<HistoryEvent> events = HistoryFiles::read(folder.path(), first, last, errors);
        QVERIFY(errors.isEmpty());
        QCOMPARE(events.size(), 3);
        QCOMPARE(events.at(1).kind, HistoryEvent::Kind::Stopped);
        QCOMPARE(events.at(2), started);
        events = HistoryFiles::read(folder.path(), last, last, errors);
        QCOMPARE(events.size(), 2);
        QCOMPARE(events.at(1), started);
    }

    void downtimeEndsWhereWatchingStopped()
    {
        const QDateTime nine(QDate(2026, 12, 21), QTime(9, 0));
        const QHash<int, HistoryPlace> places{
            {1, {QStringLiteral("Main"), QStringLiteral("SW"), QStringLiteral("10.0.0.1")}}};
        HistoryRecorder recorder;
        recorder.update({{1, NodeState::Up}}, places, nine);
        QList<HistoryEvent> events =
            recorder.update({{1, NodeState::Down}}, places, nine.addSecs(10));
        // Asleep from a minute later till the night is over.
        events += recorder.interrupt(nine.addSecs(70));
        const QDateTime wake = nine.addSecs(14 * 3600);
        events += recorder.update({{1, NodeState::Unknown}}, places, wake);
        events += recorder.update({{1, NodeState::Down}}, places, wake.addSecs(30));
        events += recorder.update({{1, NodeState::Up}}, places, wake.addSecs(90));
        const QList<NodeSummary> summaries = summarize(events, nine, wake.addSecs(100));
        QCOMPARE(summaries.size(), 1);
        QCOMPARE(summaries.at(0).falls, 2);
        QCOMPARE(summaries.at(0).downSeconds, 60 + 60);
    }

    void writesAfterACutOffLine()
    {
        QTemporaryDir temporary;
        const QDateTime time(QDate(2026, 12, 29), QTime(9, 0));
        QFile file(HistoryFiles::pathFor(temporary.path(), time.date()));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("time,event,map,node,address,from,to,lasted_s,reason\n2026-12-29 08:00:00,state,Ma");
        file.close();
        QString error;
        QVERIFY2(HistoryFiles::append(temporary.path(),
                                      program(time, HistoryEvent::Kind::Started), error),
                 qPrintable(error));
        QStringList errors;
        const QList<HistoryEvent> events =
            HistoryFiles::read(temporary.path(), time.date(), time.date(), errors);
        QCOMPARE(events.size(), 1);
        QVERIFY(events.first() == program(time, HistoryEvent::Kind::Started));
        QCOMPARE(errors.size(), 1);
    }

    void keepsThirtyDays()
    {
        QTemporaryDir temporary;
        const QDir folder(temporary.path());
        for (const char *name : {"2026-10.csv", "2026-11.csv", "2026-11-21.csv",
                                 "2026-11-22.csv", "2026-12-21.csv", "notes.csv"}) {
            QFile file(folder.filePath(QLatin1String(name)));
            QVERIFY(file.open(QIODevice::WriteOnly));
        }
        // The first event of a day, with no start of the program.
        const QDateTime time(QDate(2026, 12, 22), QTime(0, 5));
        QString error;
        QVERIFY2(HistoryFiles::append(folder.path(),
                                      change(time, QStringLiteral("A"), NodeState::Up,
                                             NodeState::Down, 10),
                                      error),
                 qPrintable(error));
        // The month whose last days are kept stays.
        QStringList left = folder.entryList(QDir::Files);
        left.sort();
        QStringList expected{QStringLiteral("2026-11.csv"), QStringLiteral("2026-11-22.csv"),
                             QStringLiteral("2026-12-21.csv"), QStringLiteral("2026-12-22.csv"),
                             QStringLiteral("notes.csv")};
        expected.sort();
        QCOMPARE(left, expected);
    }
};

QTEST_GUILESS_MAIN(TestHistory)
#include "test_history.moc"
