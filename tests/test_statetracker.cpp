#include "networkmap.h"
#include "statetracker.h"

#include <QSet>
#include <QtTest>

#include <utility>

using namespace pingala;

namespace {

// A network in which chosen nodes do not answer, asked the way the program
// asks: each node once per two seconds, one after another, a miss known only
// after the timeout.
class Network
{
public:
    // Nodes are given as {number, parent, has an address}.
    struct NodeSpec
    {
        int id;
        int parent;
        bool hasAddress = true;
    };

    explicit Network(const QList<NodeSpec> &nodes)
        : m_config(frequentConfig())
        , tracker(m_config)
    {
        NetworkMap map;
        map.root = nodes.first().id;
        for (const NodeSpec &spec : nodes) {
            MapNode node;
            node.id = spec.id;
            node.name = QString::number(spec.id);
            if (spec.hasAddress) {
                node.host = QStringLiteral("10.0.0.%1").arg(spec.id);
                m_asked.append(spec.id);
            }
            map.nodes.append(node);
            if (spec.parent != NO_NODE)
                map.links.append(MapLink{spec.parent, spec.id, QString()});
        }
        tracker.setMap(map, 0);
    }

    // Lets the time pass; every state a node was in meanwhile is remembered.
    void run(int seconds)
    {
        const qint64 end = m_now + seconds * 1000;
        const qint64 step = m_config.intervalMs / m_asked.size();
        while (m_now < end) {
            m_now += step;
            while (!m_lost.isEmpty() && m_lost.first().second + m_config.timeoutMs <= m_now) {
                const std::pair<int, qint64> lost = m_lost.takeFirst();
                tracker.addMiss(lost.first, lost.second, m_now);
                remember();
            }
            const int id = m_asked.at(m_next);
            m_next = (m_next + 1) % int(m_asked.size());
            if (noNetwork)
                tracker.addNoNetwork(id, m_now, m_now);
            else if (silent.contains(id))
                m_lost.append(std::make_pair(id, m_now));
            else
                tracker.addReply(id, rtt, m_now, m_now);
            remember();
        }
    }

    bool wasEver(int id, NodeState state) const { return m_seen.value(id).contains(int(state)); }
    void forgetSeen() { m_seen.clear(); }
    qint64 now() const { return m_now; }

private:
    // The times in the tests are counted for this interval, not the usual one.
    static MonitorConfig frequentConfig()
    {
        MonitorConfig config;
        config.intervalMs = 2000;
        return config;
    }

    void remember()
    {
        const QList<int> changed = tracker.takeChanged();
        for (int id : changed)
            m_seen[id].insert(int(tracker.state(id)));
    }

    MonitorConfig m_config;
    QList<int> m_asked;
    int m_next = 0;
    qint64 m_now = 0;
    QList<std::pair<int, qint64>> m_lost;
    QHash<int, QSet<int>> m_seen;

public:
    StateTracker tracker;
    QSet<int> silent;
    bool noNetwork = false;
    double rtt = 1.0;
};

// Root 1, switch 2, and 3, 4, 5 behind it.
using Nodes = QList<Network::NodeSpec>;
const Nodes TREE = {{1, 0}, {2, 1}, {3, 2}, {4, 2}, {5, 2}};
// The same, but the switch has no address.
const Nodes BLIND_TREE = {{1, 0}, {2, 1, false}, {3, 2}, {4, 2}, {5, 2}};

} // namespace

#define COMPARE_STATE(network, id, expected) \
    QCOMPARE(int((network).tracker.state(id)), int(NodeState::expected))

class TestStateTracker : public QObject
{
    Q_OBJECT

private slots:
    void tellsWhy()
    {
        Network network(TREE);
        network.run(20);
        network.silent = {2, 3, 4, 5};
        network.run(30);
        QVERIFY(network.tracker.reason(2).misses >= network.tracker.reason(1).misses + 3);
        QCOMPARE(network.tracker.reason(3).behind, 2);
        QCOMPARE(network.tracker.reason(3).misses, 0);

        Network slow(Nodes{{1, 0}, {2, 1}});
        slow.rtt = 500;
        slow.run(30);
        QCOMPARE(slow.tracker.reason(2).slowRttMs, 500);
        QCOMPARE(slow.tracker.reason(2).lossPercent, 0);
    }

    void goesUpAndDown()
    {
        Network network(Nodes{{1, 0}, {2, 1}});
        COMPARE_STATE(network, 2, Unknown);
        network.run(3);
        COMPARE_STATE(network, 2, Up);
        network.silent = {2};
        network.run(4); // two misses at the most
        QVERIFY(!network.wasEver(2, NodeState::Down));
        network.run(6);
        COMPARE_STATE(network, 2, Down);
        COMPARE_STATE(network, 1, Up);
        network.silent.clear();
        network.run(5);
        COMPARE_STATE(network, 2, Up);
        // The losses of the failure do not make it work badly afterwards.
        QVERIFY(!network.wasEver(1, NodeState::Degraded));
        network.forgetSeen();
        network.run(60);
        QVERIFY(!network.wasEver(2, NodeState::Degraded));
    }

    // Whatever the moment the switch falls at, only it becomes red.
    void oneFailureOneRedNode()
    {
        for (int second = 10; second < 16; ++second) {
            Network network(TREE);
            network.run(second);
            network.silent = {2, 3, 4, 5};
            network.run(20);
            COMPARE_STATE(network, 1, Up);
            COMPARE_STATE(network, 2, Down);
            for (int id : {3, 4, 5}) {
                COMPARE_STATE(network, id, Unreachable);
                QVERIFY(!network.wasEver(id, NodeState::Down));
            }
        }
    }

    void nodesBehindGetTimeToStart()
    {
        Network network(TREE);
        network.run(10);
        network.silent = {2, 3, 4, 5};
        network.run(20);
        network.silent = {3, 4}; // the switch is back, and 5 at once
        network.run(20);
        COMPARE_STATE(network, 2, Up);
        COMPARE_STATE(network, 5, Up);
        COMPARE_STATE(network, 3, Unreachable);
        network.silent = {4}; // 3 has started, 4 never will
        network.run(30);
        COMPARE_STATE(network, 3, Up);
        QVERIFY(!network.wasEver(3, NodeState::Down));
        COMPARE_STATE(network, 4, Down);
    }

    void nodeDownBeforeSwitchStaysDown()
    {
        Network network(TREE);
        network.run(10);
        network.silent = {3};
        network.run(20);
        network.silent = {2, 3, 4, 5};
        network.run(20);
        COMPARE_STATE(network, 3, Down);
        COMPARE_STATE(network, 4, Unreachable);
    }

    void answersBehindSilentNode()
    {
        Network network(TREE);
        network.silent = {2};
        network.run(20);
        COMPARE_STATE(network, 2, Down);
        COMPARE_STATE(network, 3, Up);
    }

    void nodeWithoutAddressIsLikelyDown()
    {
        for (int second = 10; second < 16; ++second) {
            Network network(BLIND_TREE);
            network.run(second);
            COMPARE_STATE(network, 2, NotChecked);
            network.silent = {3, 4, 5};
            network.run(20);
            COMPARE_STATE(network, 2, LikelyDown);
            for (int id : {3, 4, 5})
                QVERIFY(!network.wasEver(id, NodeState::Down));
            network.silent.clear();
            network.run(10);
            COMPARE_STATE(network, 2, NotChecked);
            COMPARE_STATE(network, 3, Up);
        }
    }

    void partBehindNodeWithoutAddress()
    {
        Network network(BLIND_TREE);
        network.run(10);
        network.silent = {3, 4};
        network.run(20);
        COMPARE_STATE(network, 2, NotChecked);
        COMPARE_STATE(network, 3, Down);
        COMPARE_STATE(network, 4, Down);
        COMPARE_STATE(network, 5, Up);
    }

    void singleNodeBehindNodeWithoutAddress()
    {
        Network network(Nodes{{1, 0}, {2, 1, false}, {3, 2}});
        network.run(10);
        network.silent = {3};
        network.run(20);
        COMPARE_STATE(network, 2, NotChecked);
        COMPARE_STATE(network, 3, Down);
    }

    void nodeWithoutAddressBehindFallen()
    {
        Network network(Nodes{{1, 0}, {2, 1}, {3, 2, false}, {4, 3}, {5, 3}});
        network.run(10);
        network.silent = {2, 4, 5};
        network.run(20);
        COMPARE_STATE(network, 2, Down);
        COMPARE_STATE(network, 3, Unreachable);
        COMPARE_STATE(network, 4, Unreachable);
        QVERIFY(!network.wasEver(3, NodeState::LikelyDown));
    }

    void slowNodeWorksBadly()
    {
        Network network(Nodes{{1, 0}});
        network.run(10);
        network.rtt = 500;
        network.run(60);
        COMPARE_STATE(network, 1, Degraded);
        network.rtt = 1;
        network.run(50); // the slow answers leave the window only now
        COMPARE_STATE(network, 1, Degraded);
        network.run(30);
        COMPARE_STATE(network, 1, Up);
    }

    void countsLosses()
    {
        StateTracker tracker;
        NetworkMap map;
        map.root = 1;
        MapNode node;
        node.id = 1;
        node.host = QStringLiteral("a");
        map.nodes = {node};
        tracker.setMap(map, 0);
        tracker.addReply(1, 2, 0, 0);
        tracker.addMiss(1, 1, 1);
        tracker.addReply(1, 4, 2, 2);
        tracker.addMiss(1, 3, 3);
        // Two of twenty are the limit, not over it.
        QVERIFY(tracker.state(1) == NodeState::Up);
        const NodeStats stats = tracker.stats(1, 10);
        QCOMPARE(stats.lossPercent, 50);
        QCOMPARE(stats.minRtt, 2.0);
        QCOMPARE(stats.averageRtt, 3.0);
        QCOMPARE(stats.maxRtt, 4.0);
        QVERIFY(stats.lastRtt < 0);
        tracker.addReply(1, 1, 4, 4);
        tracker.addMiss(1, 5, 5);
        QVERIFY(tracker.state(1) == NodeState::Degraded);
        // The outcome of an earlier request changes nothing.
        tracker.addReply(1, 9, 2, 6);
        QCOMPARE(tracker.stats(1, 10).maxRtt, 4.0);
    }

    void ownIntervalHolds()
    {
        const MonitorConfig config;
        NodeLimits limits;
        QCOMPARE(config.forNode(limits).intervalMs, config.intervalMs);
        limits.intervalMs = 500;
        QCOMPARE(config.forNode(limits).intervalMs, 500);
        QCOMPARE(config.forNode(limits).timeoutMs, 500); // not beyond the next request
        limits.intervalMs = 10000;
        QCOMPARE(config.forNode(limits).intervalMs, 10000);
        QCOMPARE(config.forNode(limits).timeoutMs, config.timeoutMs);
    }

    void ownLimitsHold()
    {
        StateTracker tracker;
        NetworkMap map;
        map.root = 1;
        for (int id : {1, 2}) {
            MapNode node;
            node.id = id;
            node.host = QString::number(id);
            map.nodes.append(node);
        }
        map.nodes[1].limits.downAfter = 5;
        map.nodes[1].limits.slowMs = 1000;
        tracker.setMap(map, 0);
        for (int i = 0; i < 10; ++i) {
            tracker.addReply(1, 500, i, i);
            tracker.addReply(2, 500, i, i);
        }
        QVERIFY(tracker.state(1) == NodeState::Degraded);
        QVERIFY(tracker.state(2) == NodeState::Up);
        for (int i = 10; i < 14; ++i) {
            tracker.addMiss(1, i, i);
            tracker.addMiss(2, i, i);
        }
        QVERIFY(tracker.state(1) == NodeState::Down);
        QVERIFY(tracker.state(2) != NodeState::Down);
        tracker.addMiss(2, 14, 14);
        QVERIFY(tracker.state(2) == NodeState::Down);
    }

    // A node asked seldom, behind a switch or with the network gone.
    void seldomAskedNode()
    {
        NetworkMap map;
        map.root = 1;
        for (int id : {1, 2}) {
            MapNode node;
            node.id = id;
            node.host = QString::number(id);
            map.nodes.append(node);
        }
        map.links = {MapLink{1, 2, QString()}};
        map.nodes[1].limits.intervalMs = 60000;

        StateTracker tracker;
        tracker.setMap(map, 0);
        tracker.addReply(1, 1, 0, 0);
        tracker.addReply(2, 1, 0, 0);
        for (qint64 time = 2000; time <= 10000; time += 2000)
            tracker.addNoNetwork(1, time, time);
        QVERIFY(!tracker.isOnline()); // the old answer of node 2 proves nothing
        QVERIFY(tracker.state(1) == NodeState::Unknown);

        tracker.setMap(map, 0);
        tracker.addReply(2, 1, 0, 0);
        qint64 time = 0;
        const auto pass = [&](int seconds, bool answers) {
            for (const qint64 end = time + seconds * 1000; time < end;) {
                time += 2000;
                if (answers)
                    tracker.addReply(1, 1, time, time);
                else
                    tracker.addMiss(1, time, time);
                if (time % 60000 == 0)
                    tracker.addMiss(2, time, time);
            }
        };
        pass(240, false);
        QVERIFY(tracker.state(1) == NodeState::Down);
        QVERIFY(tracker.state(2) == NodeState::Unreachable);
        // The common time to start is over before node 2 is asked at all.
        pass(50, true);
        QVERIFY(tracker.state(1) == NodeState::Up);
        QVERIFY(tracker.state(2) == NodeState::Unreachable);
        pass(200, true);
        QVERIFY(tracker.state(2) == NodeState::Down);
    }

    void waitsForTheFirstOutcomeOfTheWay()
    {
        NetworkMap map;
        map.root = 1;
        for (int id : {1, 2, 3}) {
            MapNode node;
            node.id = id;
            node.host = QString::number(id);
            map.nodes.append(node);
        }
        map.links = {MapLink{1, 2, QString()}, MapLink{2, 3, QString()}};
        map.nodes[1].limits.intervalMs = 600000;

        StateTracker tracker;
        tracker.setMap(map, 0);
        for (int id : {1, 2, 3})
            tracker.setAsked(id, true);
        for (qint64 time = 1000; time <= 5000; time += 1000) {
            tracker.addReply(1, 1, time, time);
            tracker.addMiss(3, time, time);
        }
        QVERIFY(tracker.state(3) == NodeState::Unknown);
        // One whose name is not found is looked past.
        tracker.setAsked(2, false);
        tracker.addMiss(3, 6000, 6000);
        QVERIFY(tracker.state(3) == NodeState::Down);
    }

    void oneUnroutedNodeFirstIsNoLostNetwork()
    {
        NetworkMap map;
        map.root = 1;
        for (int id : {1, 2}) {
            MapNode node;
            node.id = id;
            node.host = QString::number(id);
            map.nodes.append(node);
        }

        StateTracker tracker;
        tracker.setMap(map, 0);
        tracker.setAsked(1, true);
        tracker.setAsked(2, true);
        tracker.addNoNetwork(1, 1000, 1000);
        QVERIFY(tracker.isOnline());
        tracker.addReply(2, 1, 1000, 1000);
        QVERIFY(tracker.isOnline());

        map.nodes.removeLast();
        tracker.setMap(map, 0);
        tracker.setAsked(1, true);
        tracker.addNoNetwork(1, 1000, 1000);
        QVERIFY(!tracker.isOnline());
    }

    void noNetworkIsNobodysFailure()
    {
        Network network(TREE);
        network.run(10);
        network.noNetwork = true;
        network.run(20);
        QVERIFY(!network.tracker.isOnline());
        for (int id = 1; id <= 5; ++id) {
            COMPARE_STATE(network, id, Unknown);
            QVERIFY(!network.wasEver(id, NodeState::Down));
        }
        network.noNetwork = false;
        network.run(5);
        QVERIFY(network.tracker.isOnline());
        COMPARE_STATE(network, 3, Up);
    }

    void resetForgetsEverything()
    {
        Network network(TREE);
        network.silent = {2, 3, 4, 5};
        network.run(20);
        network.tracker.reset(network.now());
        for (int id = 1; id <= 5; ++id)
            COMPARE_STATE(network, id, Unknown);
    }
};

QTEST_GUILESS_MAIN(TestStateTracker)
#include "test_statetracker.moc"
