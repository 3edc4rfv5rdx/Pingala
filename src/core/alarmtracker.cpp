#include "alarmtracker.h"

#include <algorithm>

namespace pingala {

namespace {

bool works(NodeState state)
{
    return state == NodeState::Up || state == NodeState::Degraded;
}

// Whether some node behind this one answers.
bool worksBehind(const QHash<int, int> &parents, const QHash<int, NodeState> &states, int id)
{
    for (auto it = states.cbegin(); it != states.cend(); ++it) {
        if (!works(it.value()))
            continue;
        for (int before = parents.value(it.key()); before != NO_NODE;
             before = parents.value(before)) {
            if (before == id)
                return true;
        }
    }
    return false;
}

// Whether the node is drawn orange or yellow. 'before': whether it was, which
// holds while nothing is known of it.
bool warns(const MapNode &node, NodeState state, bool before)
{
    if (node.maintenance)
        return false;
    if (state == NodeState::Unknown || state == NodeState::NotChecked)
        return before;
    if (node.noAlarm)
        return state == NodeState::Down || state == NodeState::LikelyDown;
    return state == NodeState::Degraded;
}

} // namespace

AlarmEvent AlarmTracker::update(const NetworkMap &map, const QHash<int, NodeState> &states,
                                bool online)
{
    bool fell = false;
    m_newlyFallen.clear();
    m_newlyRisen.clear();

    const QSet<int> downBefore = m_down;
    const QHash<int, bool> fallenBefore = m_fallen;
    m_down.clear();
    m_fallen.clear();
    const QSet<int> warnedBefore = m_warned;
    m_warned.clear();
    m_newWarning = false;
    const QHash<int, int> parents = nodeParents(map);
    for (const MapNode &node : map.nodes) {
        const NodeState state = states.value(node.id);
        const bool warnedAlready = warnedBefore.contains(node.id);
        if (warns(node, state, warnedAlready)) {
            m_warned.insert(node.id);
            m_newWarning = m_newWarning || !warnedAlready;
        }
        if (node.isSilent())
            continue;
        const bool hadFallen = fallenBefore.contains(node.id);
        const bool acknowledged = fallenBefore.value(node.id);
        switch (state) {
        case NodeState::Down:
        case NodeState::LikelyDown:
            m_fallen.insert(node.id, acknowledged);
            m_down.insert(node.id);
            if (!hadFallen) {
                m_newlyFallen.insert(node.id);
                m_recordedFalls.insert(node.id);
            }
            fell = fell || (!acknowledged && !downBefore.contains(node.id));
            break;
        case NodeState::Up:
        case NodeState::Degraded:
            if (hadFallen)
                m_newlyRisen.insert(node.id);
            break;
        case NodeState::NotChecked:
            // Also the state in which nothing is known yet of a node with no
            // address.
            if (hadFallen && worksBehind(parents, states, node.id))
                m_newlyRisen.insert(node.id);
            else if (hadFallen)
                m_fallen.insert(node.id, acknowledged);
            break;
        case NodeState::Unknown:
            if (hadFallen)
                m_fallen.insert(node.id, acknowledged);
            break;
        case NodeState::Unreachable:
            break; // now a part of a larger failure
        }
    }

    bool rose = !m_newlyRisen.isEmpty();
    if (!online) {
        if (!m_noNetwork) {
            m_noNetwork = true;
            m_networkLossRecorded = true;
            m_noNetworkAcknowledged = false;
            return AlarmEvent::NoNetwork;
        }
    } else if (m_noNetwork) {
        // After a sleep nothing is known for a while, the network included.
        const bool known = std::any_of(states.cbegin(), states.cend(), [](NodeState state) {
            return state != NodeState::Unknown && state != NodeState::NotChecked;
        });
        const bool anyAsked = std::any_of(map.nodes.cbegin(), map.nodes.cend(),
                                          [](const MapNode &node) { return !node.host.isEmpty(); });
        rose = rose || known;
        m_noNetwork = !known && anyAsked;
    }
    return fell ? AlarmEvent::Fall : rose ? AlarmEvent::Rise : AlarmEvent::None;
}

void AlarmTracker::acknowledge()
{
    m_noNetworkAcknowledged = true;
    for (int id : m_down)
        m_fallen.insert(id, true);
}

void AlarmTracker::remind()
{
    m_noNetworkAcknowledged = false;
    for (bool &acknowledged : m_fallen)
        acknowledged = false;
}

void AlarmTracker::startRecord()
{
    m_recordedFalls.clear();
    m_networkLossRecorded = false;
}

AlarmEvent AlarmTracker::pending() const
{
    if (m_noNetwork && !m_noNetworkAcknowledged)
        return AlarmEvent::NoNetwork;
    return unacknowledged().isEmpty() ? AlarmEvent::None : AlarmEvent::Fall;
}

QSet<int> AlarmTracker::unacknowledged() const
{
    QSet<int> ids;
    for (int id : m_down) {
        if (!m_fallen.value(id))
            ids.insert(id);
    }
    return ids;
}

} // namespace pingala
