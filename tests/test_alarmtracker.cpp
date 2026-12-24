#include "alarmtracker.h"

#include <QtTest>

using namespace pingala;

namespace {

using States = QHash<int, NodeState>;

// Root 1, switch 2 with no address, 3 and 4 behind it.
NetworkMap sampleMap()
{
    NetworkMap map;
    map.root = 1;
    for (int id = 1; id <= 4; ++id) {
        MapNode node;
        node.id = id;
        if (id != 2)
            node.host = QString::number(id);
        map.nodes.append(node);
    }
    map.links = {MapLink{1, 2, QString()}, MapLink{2, 3, QString()}, MapLink{2, 4, QString()}};
    return map;
}

const States NOTHING_KNOWN = {{1, NodeState::Unknown},
                              {2, NodeState::NotChecked},
                              {3, NodeState::Unknown},
                              {4, NodeState::Unknown}};
const States ALL_WELL = {{1, NodeState::Up},
                         {2, NodeState::NotChecked},
                         {3, NodeState::Up},
                         {4, NodeState::Up}};

// All is well but for this.
States with(int id, NodeState state)
{
    States states = ALL_WELL;
    states.insert(id, state);
    return states;
}

} // namespace

#define COMPARE_EVENT(actual, expected) QCOMPARE(int(actual), int(AlarmEvent::expected))

class TestAlarmTracker : public QObject
{
    Q_OBJECT

private slots:
    void fallsAndRises()
    {
        const NetworkMap map = sampleMap();
        AlarmTracker alarms;
        COMPARE_EVENT(alarms.update(map, NOTHING_KNOWN, true), None);
        COMPARE_EVENT(alarms.update(map, ALL_WELL, true), None);
        COMPARE_EVENT(alarms.update(map, with(3, NodeState::Degraded), true), None);
        COMPARE_EVENT(alarms.update(map, with(3, NodeState::Down), true), Fall);
        COMPARE_EVENT(alarms.update(map, with(3, NodeState::Down), true), None);
        COMPARE_EVENT(alarms.pending(), Fall);
        QCOMPARE(alarms.unacknowledged(), QSet<int>{3});

        alarms.acknowledge();
        COMPARE_EVENT(alarms.pending(), None);
        COMPARE_EVENT(alarms.update(map, with(3, NodeState::Down), true), None);
        // Another one is news, the first is not.
        States both = with(3, NodeState::Down);
        both.insert(4, NodeState::Down);
        COMPARE_EVENT(alarms.update(map, both, true), Fall);
        QCOMPARE(alarms.unacknowledged(), QSet<int>{4});
        QCOMPARE(alarms.newlyFallen(), QSet<int>{4});
        QVERIFY(alarms.newlyRisen().isEmpty());

        COMPARE_EVENT(alarms.update(map, ALL_WELL, true), Rise);
        QVERIFY(alarms.newlyFallen().isEmpty());
        QCOMPARE(alarms.newlyRisen(), (QSet<int>{3, 4}));
        COMPARE_EVENT(alarms.pending(), None);
        // Acknowledged once, it is an alarm again the next time.
        COMPARE_EVENT(alarms.update(map, with(3, NodeState::Down), true), Fall);
        QCOMPARE(alarms.unacknowledged(), QSet<int>{3});
    }

    void unreachableIsSilent()
    {
        const NetworkMap map = sampleMap();
        AlarmTracker alarms;
        alarms.update(map, ALL_WELL, true);
        const States fallen = {{1, NodeState::Up},
                               {2, NodeState::LikelyDown},
                               {3, NodeState::Unreachable},
                               {4, NodeState::Unreachable}};
        COMPARE_EVENT(alarms.update(map, fallen, true), Fall);
        QCOMPARE(alarms.unacknowledged(), QSet<int>{2});
        COMPARE_EVENT(alarms.update(map, ALL_WELL, true), Rise);
        COMPARE_EVENT(alarms.update(map, ALL_WELL, true), None);
    }

    void maintenanceIsSilent()
    {
        NetworkMap map = sampleMap();
        map.nodes[2].maintenance = true;
        AlarmTracker alarms;
        COMPARE_EVENT(alarms.update(map, with(3, NodeState::Down), true), None);
        COMPARE_EVENT(alarms.update(map, ALL_WELL, true), None);
        // Over, with the node still down.
        alarms.update(map, with(3, NodeState::Down), true);
        map.nodes[2].maintenance = false;
        COMPARE_EVENT(alarms.update(map, with(3, NodeState::Down), true), Fall);
        // Begun because of the alarm: that is an answer to it.
        map.nodes[2].maintenance = true;
        COMPARE_EVENT(alarms.update(map, with(3, NodeState::Down), true), None);
        COMPARE_EVENT(alarms.pending(), None);
    }

    void noAlarmIsSilent()
    {
        NetworkMap map = sampleMap();
        map.nodes[2].noAlarm = true;
        AlarmTracker alarms;
        COMPARE_EVENT(alarms.update(map, with(3, NodeState::Down), true), None);
        COMPARE_EVENT(alarms.pending(), None);
        COMPARE_EVENT(alarms.update(map, ALL_WELL, true), None);
    }

    void orangeAndYellowWarnOnce()
    {
        NetworkMap map = sampleMap();
        map.nodes[3].noAlarm = true;
        AlarmTracker alarms;
        alarms.update(map, ALL_WELL, true);
        QVERIFY(!alarms.hasNewWarning());
        COMPARE_EVENT(alarms.update(map, with(3, NodeState::Degraded), true), None);
        QVERIFY(alarms.hasNewWarning());
        alarms.update(map, with(3, NodeState::Degraded), true);
        QVERIFY(!alarms.hasNewWarning());
        // Nothing known for a while is no news afterwards.
        alarms.update(map, NOTHING_KNOWN, true);
        alarms.update(map, with(3, NodeState::Degraded), true);
        QVERIFY(!alarms.hasNewWarning());
        alarms.update(map, with(4, NodeState::Down), true);
        QVERIFY(alarms.hasNewWarning());
    }

    void noNetworkIsOneAlarm()
    {
        const NetworkMap map = sampleMap();
        AlarmTracker alarms;
        States states = with(3, NodeState::Down);
        alarms.update(map, states, true);
        alarms.acknowledge();
        COMPARE_EVENT(alarms.update(map, NOTHING_KNOWN, false), NoNetwork);
        COMPARE_EVENT(alarms.pending(), NoNetwork);
        QVERIFY(alarms.unacknowledged().isEmpty());
        alarms.acknowledge();
        COMPARE_EVENT(alarms.pending(), None);
        // Back, though nothing is known yet; then the node is down as before,
        // which the user knows.
        COMPARE_EVENT(alarms.update(map, NOTHING_KNOWN, true), None);
        states.insert(3, NodeState::Unknown);
        COMPARE_EVENT(alarms.update(map, states, true), Rise);
        COMPARE_EVENT(alarms.update(map, with(3, NodeState::Down), true), None);
        COMPARE_EVENT(alarms.pending(), None);
        COMPARE_EVENT(alarms.update(map, ALL_WELL, true), Rise);
    }

    // Nothing known of a switch with no address looks like nothing wrong.
    void sleepIsNoRise()
    {
        const NetworkMap map = sampleMap();
        AlarmTracker alarms;
        States fallen = NOTHING_KNOWN;
        fallen.insert(1, NodeState::Up);
        fallen.insert(2, NodeState::LikelyDown);
        COMPARE_EVENT(alarms.update(map, fallen, true), Fall);
        COMPARE_EVENT(alarms.update(map, NOTHING_KNOWN, true), None);
        fallen.insert(2, NodeState::NotChecked);
        COMPARE_EVENT(alarms.update(map, fallen, true), None); // only the root answers
        // Not acknowledged before: told again.
        fallen.insert(2, NodeState::LikelyDown);
        COMPARE_EVENT(alarms.update(map, fallen, true), Fall);
        COMPARE_EVENT(alarms.update(map, ALL_WELL, true), Rise);
    }

    void restingNodeIsSilent()
    {
        NetworkMap map = sampleMap();
        map.nodes[0].roundTheClock = true;
        AlarmTracker alarms;
        COMPARE_EVENT(alarms.update(map, with(3, NodeState::Down), true), Fall);
        // Not a rise: nothing is known of it.
        const States resting = {{1, NodeState::Up},
                                {2, NodeState::NotChecked},
                                {3, NodeState::NotChecked},
                                {4, NodeState::NotChecked}};
        COMPARE_EVENT(alarms.update(restingMap(map), resting, true), None);
        COMPARE_EVENT(alarms.pending(), None);
        COMPARE_EVENT(alarms.update(map, with(3, NodeState::Unknown), true), None);
        COMPARE_EVENT(alarms.update(map, with(3, NodeState::Down), true), Fall);
    }

    void recordsNight()
    {
        const NetworkMap map = sampleMap();
        AlarmTracker alarms;
        alarms.update(map, with(3, NodeState::Down), true);
        alarms.acknowledge();
        alarms.startRecord(); // 3 is down since the day
        QVERIFY(alarms.recordedFalls().isEmpty());
        States both = with(3, NodeState::Down);
        both.insert(4, NodeState::Down);
        alarms.update(map, both, true);
        alarms.acknowledge();
        alarms.update(map, with(3, NodeState::Down), true);
        QCOMPARE(alarms.recordedFalls(), QSet<int>{4});
        QVERIFY(!alarms.isNetworkLossRecorded());
        alarms.update(map, NOTHING_KNOWN, false);
        QVERIFY(alarms.isNetworkLossRecorded());
        alarms.update(map, with(3, NodeState::Down), true);
        QCOMPARE(alarms.recordedFalls(), QSet<int>{4}); // 3 did not fall again

        COMPARE_EVENT(alarms.pending(), None);
        alarms.remind();
        COMPARE_EVENT(alarms.pending(), Fall);
        QCOMPARE(alarms.unacknowledged(), QSet<int>{3});
    }

    void forgetsRemovedNodes()
    {
        NetworkMap map = sampleMap();
        AlarmTracker alarms;
        alarms.update(map, with(4, NodeState::Down), true);
        map.nodes.removeLast();
        map.links.removeLast();
        States states = ALL_WELL;
        states.remove(4);
        COMPARE_EVENT(alarms.update(map, states, true), None);
        COMPARE_EVENT(alarms.pending(), None);
        // An empty map has nothing to tell the return of the network by.
        alarms.update(map, NOTHING_KNOWN, false);
        COMPARE_EVENT(alarms.update(NetworkMap(), States(), true), None);
        COMPARE_EVENT(alarms.pending(), None);
    }
};

QTEST_APPLESS_MAIN(TestAlarmTracker)
#include "test_alarmtracker.moc"
