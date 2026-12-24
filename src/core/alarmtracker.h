#pragma once

#include "networkmap.h"
#include "nodestate.h"

#include <QHash>
#include <QSet>

namespace pingala {

// How alarms are given.
struct AlarmConfig
{
    // The background flashes, and a frame stays until the alarm is
    // acknowledged.
    bool flash = true;
    // An alarm is given again this often until then.
    int repeatSeconds = 60;
    // Alarms are heard: a node down or the network lost, one that works again,
    // and a warning.
    bool sound = true;
    // How loud, as it is heard: 100 is that of the output itself.
    int volumePercent = 100;
    // The id of the output they are heard from; empty: the system's own.
    QString soundDevice;
    // Which of the sounds are played while 'sound' is on. That of a fall is
    // also that of a lost network.
    bool fallOn = true;
    bool riseOn = true;
    bool warningOn = true;
    // WAV files of the user; empty: the built-in ones.
    QString fallSound;
    QString riseSound;
    QString warningSound;
};
constexpr Range REPEAT_SECONDS_RANGE{10, 3600};
// Never nothing: silence is the business of 'sound'.
constexpr Range VOLUME_PERCENT_RANGE{1, 100};

// What is to be told to the user.
enum class AlarmEvent {
    None,
    Rise,      // a node, or the network, works again
    Fall,      // a node went down
    NoNetwork, // nothing can leave this computer
};

// Tells from the states of the nodes what deserves an alarm, and remembers
// what the user has acknowledged. Nodes behind one that is down, and nodes
// silent nodes, give none.
class AlarmTracker
{
public:
    // Another map: forgets everything.
    void reset() { *this = AlarmTracker(); }

    // Takes the states of now and returns the gravest of what has happened
    // since the last call. 'online': requests can leave this computer.
    AlarmEvent update(const NetworkMap &map, const QHash<int, NodeState> &states, bool online);

    // The nodes that went down, or work again, as seen by the last update().
    const QSet<int> &newlyFallen() const { return m_newlyFallen; }
    const QSet<int> &newlyRisen() const { return m_newlyRisen; }

    // Whether the last update() saw a node turn orange, a poor one, or yellow,
    // one with no alarm that is down. That is shown and heard, but is no alarm.
    bool hasNewWarning() const { return m_newWarning; }

    // The user knows of all that is wrong now.
    void acknowledge();
    // All that is wrong now is to be acknowledged anew.
    void remind();

    // Forgets what went wrong until now.
    void startRecord();
    // What went wrong since then, whether it works again or not.
    const QSet<int> &recordedFalls() const { return m_recordedFalls; }
    bool isNetworkLossRecorded() const { return m_networkLossRecorded; }

    // What is wrong and not acknowledged: NoNetwork, Fall or None.
    AlarmEvent pending() const;
    // The nodes of such a Fall.
    QSet<int> unacknowledged() const;

private:
    // The nodes that went down and are not known to work again, and whether
    // the user knows. They stay here while the network is away and nothing is
    // known of them.
    QHash<int, bool> m_fallen;
    // Those of them seen down at the last call.
    QSet<int> m_down;
    bool m_noNetwork = false;
    bool m_noNetworkAcknowledged = false;
    QSet<int> m_newlyFallen;
    QSet<int> m_newlyRisen;
    QSet<int> m_recordedFalls;
    // The orange and yellow ones.
    QSet<int> m_warned;
    bool m_newWarning = false;
    bool m_networkLossRecorded = false;
};

} // namespace pingala
