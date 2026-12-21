#include "monitor.h"

#include <QList>
#include <QtTest>

#include <memory>

using namespace pingala;

namespace {

// Gives every request the same outcome.
class FakePinger : public Pinger
{
public:
    bool open(QString &error) override
    {
        if (!allowed)
            error = QStringLiteral("no");
        return allowed;
    }

    void ping(int token, quint32 address, int timeoutMs) override
    {
        Q_UNUSED(timeoutMs);
        asked.append(address);
        QMetaObject::invokeMethod(
            this, [this, token] { emit finished(token, outcome, 1.0); }, Qt::QueuedConnection);
    }

    bool allowed = true;
    PingOutcome outcome = PingOutcome::Reply;
    QList<quint32> asked;
};

// Two nodes of this computer itself, so that nothing depends on the network.
NetworkMap localMap()
{
    NetworkMap map;
    map.root = 1;
    for (int id : {1, 2}) {
        MapNode node;
        node.id = id;
        node.host = QStringLiteral("127.0.0.%1").arg(id);
        map.nodes.append(node);
    }
    map.links = {MapLink{1, 2, QString()}};
    return map;
}

MonitorConfig quickConfig()
{
    MonitorConfig config;
    config.intervalMs = 20;
    config.timeoutMs = 10;
    return config;
}

} // namespace

class TestMonitor : public QObject
{
    Q_OBJECT

private slots:
    void asksEveryNode()
    {
        auto owned = std::make_unique<FakePinger>();
        FakePinger *pinger = owned.get();
        Monitor monitor(quickConfig(), std::move(owned));
        monitor.setMap(localMap());
        QTRY_VERIFY(monitor.state(1) == NodeState::Up && monitor.state(2) == NodeState::Up);
        QVERIFY(pinger->asked.contains(0x7f000001u));
        QVERIFY(pinger->asked.contains(0x7f000002u));
        QVERIFY(monitor.error().isEmpty());

        pinger->outcome = PingOutcome::Timeout;
        QTRY_VERIFY(monitor.state(1) == NodeState::Down);
        QTRY_VERIFY(monitor.state(2) == NodeState::Unreachable);
        QVERIFY(monitor.isOnline());

        pinger->outcome = PingOutcome::NoNetwork;
        QTRY_VERIFY(!monitor.isOnline());
        QVERIFY(monitor.state(1) == NodeState::Unknown);

        monitor.setMap(NetworkMap());
        QVERIFY(monitor.isOnline());
    }

    void restingNodeIsNotAsked()
    {
        auto owned = std::make_unique<FakePinger>();
        FakePinger *pinger = owned.get();
        Monitor monitor(quickConfig(), std::move(owned));
        NetworkMap map = localMap();
        map.nodes[0].roundTheClock = true;
        monitor.setMap(map);
        QTRY_VERIFY(monitor.state(1) == NodeState::Up && monitor.state(2) == NodeState::Up);
        monitor.updateMap(restingMap(map));
        QVERIFY(monitor.state(1) == NodeState::Up);
        QVERIFY(monitor.state(2) == NodeState::NotChecked);
        pinger->asked.clear();
        QTest::qWait(100);
        QVERIFY(pinger->asked.contains(0x7f000001u));
        QVERIFY(!pinger->asked.contains(0x7f000002u));
        // Nobody is asked, and that is no loss of the network.
        map.nodes[0].roundTheClock = false;
        monitor.updateMap(restingMap(map));
        QVERIFY(monitor.isOnline());
        monitor.updateMap(map);
        QVERIFY(monitor.state(2) == NodeState::Unknown);
        QTRY_VERIFY(monitor.state(2) == NodeState::Up);
    }

    void keepsStatesOfEditedMap()
    {
        auto owned = std::make_unique<FakePinger>();
        FakePinger *pinger = owned.get();
        Monitor monitor(quickConfig(), std::move(owned));
        NetworkMap map = localMap();
        monitor.setMap(map);
        QTRY_VERIFY(monitor.state(1) == NodeState::Up && monitor.state(2) == NodeState::Up);

        map.nodes[0].position = QPointF(50, 50);
        map.nodes[1].host = QStringLiteral("127.0.0.3");
        monitor.updateMap(map);
        QVERIFY(monitor.state(1) == NodeState::Up);
        QVERIFY(monitor.state(2) == NodeState::Unknown); // another address
        QTRY_VERIFY(monitor.state(2) == NodeState::Up);
        QVERIFY(pinger->asked.contains(0x7f000003u));

        map.nodes.removeFirst();
        map.links.clear();
        map.root = 2;
        monitor.updateMap(map);
        QVERIFY(monitor.state(2) == NodeState::Up);
        pinger->asked.clear();
        QTRY_VERIFY(pinger->asked.size() > 2);
        QVERIFY(!pinger->asked.contains(0x7f000001u));

        monitor.updateMap(NetworkMap());
        pinger->asked.clear();
        QTest::qWait(100);
        QVERIFY(pinger->asked.isEmpty());
    }

    void asksAtOwnInterval()
    {
        auto owned = std::make_unique<FakePinger>();
        FakePinger *pinger = owned.get();
        Monitor monitor(quickConfig(), std::move(owned));
        NetworkMap map = localMap();
        map.nodes[1].limits.intervalMs = 10 * quickConfig().intervalMs;
        monitor.setMap(map);
        QTRY_VERIFY(pinger->asked.count(0x7f000002u) >= 2);
        // Ten to one, with room for a busy computer.
        QVERIFY(pinger->asked.count(0x7f000001u) >= 3 * pinger->asked.count(0x7f000002u));
    }

    void takesNewLimits()
    {
        auto owned = std::make_unique<FakePinger>();
        FakePinger *pinger = owned.get();
        MonitorConfig config = quickConfig();
        config.intervalMs = 600000;
        Monitor monitor(config, std::move(owned));
        const NetworkMap map = localMap();
        monitor.setMap(map);
        QTest::qWait(100);
        QVERIFY(pinger->asked.count(0x7f000001u) <= 1);
        monitor.setConfig(quickConfig(), map);
        QCOMPARE(monitor.config().intervalMs, quickConfig().intervalMs);
        QTRY_VERIFY(monitor.state(1) == NodeState::Up && monitor.state(2) == NodeState::Up);
        // Others again: what is known stays.
        monitor.setConfig(config, map);
        QVERIFY(monitor.state(1) == NodeState::Up);
    }

    void tellsWhyItCannotAsk()
    {
        auto owned = std::make_unique<FakePinger>();
        owned->allowed = false;
        FakePinger *pinger = owned.get();
        Monitor monitor(quickConfig(), std::move(owned));
        monitor.setMap(localMap());
        QCOMPARE(monitor.error(), QStringLiteral("no"));
        QTest::qWait(100);
        QVERIFY(pinger->asked.isEmpty());
        QVERIFY(monitor.state(1) == NodeState::Unknown);
    }
};

QTEST_GUILESS_MAIN(TestMonitor)
#include "test_monitor.moc"
