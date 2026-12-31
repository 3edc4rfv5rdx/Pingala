#include "statetracker.h"

#include <algorithm>
#include <utility>

namespace pingala {

namespace {

// An average of fewer answers says nothing: the first one is often slow.
const int MIN_ANSWERS_FOR_AVERAGE = 5;

NodeState stateOfNothingKnown(bool hasAddress)
{
    return hasAddress ? NodeState::Unknown : NodeState::NotChecked;
}

} // namespace

MonitorConfig MonitorConfig::forNode(const NodeLimits &limits) const
{
    MonitorConfig result = *this;
    const auto take = [](int &value, int own) {
        if (own != COMMON_LIMIT)
            value = own;
    };
    take(result.intervalMs, limits.intervalMs);
    take(result.downAfter, limits.downAfter);
    take(result.lossPercent, limits.lossPercent);
    take(result.slowMs, limits.slowMs);
    result.timeoutMs = std::min(result.timeoutMs, result.intervalMs);
    return result;
}

StateTracker::StateTracker(const MonitorConfig &config)
    : m_config(config)
{
}

void StateTracker::setMap(const NetworkMap &map, qint64 now)
{
    m_nodes.clear();
    m_changed.clear();
    m_online = true;
    updateMap(map, now);
}

void StateTracker::updateMap(const NetworkMap &map, qint64 now)
{
    const QHash<int, Node> before = m_nodes;
    m_nodes.clear();
    const QHash<int, int> parents = nodeParents(map);
    for (const MapNode &source : map.nodes) {
        Node node;
        const auto known = before.constFind(source.id);
        if (known != before.constEnd() && known->host == source.host) {
            node = known.value();
            node.witnesses.clear();
        } else {
            node.host = source.host;
            node.hasAddress = !source.host.isEmpty();
            node.state = initialState(source);
            node.stateSince = now;
            m_changed.insert(source.id);
        }
        node.parent = parents.value(source.id);
        node.config = m_config.forNode(source.limits);
        // One asked seldom must have the time to miss as many answers anew.
        node.graceMs =
            std::max(node.config.graceMs, node.config.intervalMs * node.config.downAfter);
        m_nodes.insert(source.id, node);
    }
    // Each node with an address is a witness of the nodes without one
    // between it and the next address towards the root.
    for (const MapNode &source : map.nodes) {
        if (source.host.isEmpty())
            continue;
        int id = parents.value(source.id);
        while (id != NO_NODE && !m_nodes[id].hasAddress) {
            m_nodes[id].witnesses.append(source.id);
            m_nodes[id].graceMs = std::max(m_nodes[id].graceMs, m_nodes[source.id].graceMs);
            id = m_nodes[id].parent;
        }
    }
    evaluate(now);
}

void StateTracker::forget(Node &node)
{
    node.health = Health::Unknown;
    node.missesInRow = 0;
    node.repliesInRow = 0;
    node.lastAnswered = -1;
    node.silentSince = -1;
    node.window.clear();
    node.degraded = false;
    node.wellSince = -1;
    node.pathOpenSince = -1;
}

void StateTracker::reset(qint64 now)
{
    m_online = true;
    for (auto it = m_nodes.begin(); it != m_nodes.end(); ++it) {
        forget(it.value());
        it.value().heard = false;
        it.value().noNetworkSince = -1;
        setState(it.key(), it.value(), stateOfNothingKnown(it.value().hasAddress), now);
    }
}

void StateTracker::setAsked(int id, bool asked)
{
    const auto it = m_nodes.find(id);
    if (it != m_nodes.end())
        it->asked = asked;
}

StateTracker::Node *StateTracker::outcomeOf(int id, qint64 sentAt)
{
    const auto it = m_nodes.find(id);
    if (it == m_nodes.end() || !it->hasAddress || sentAt < it->lastSent)
        return nullptr;
    it->lastSent = sentAt;
    it->heard = true;
    return &it.value();
}

void StateTracker::addReply(int id, double rttMs, qint64 sentAt, qint64 now)
{
    Node *node = outcomeOf(id, sentAt);
    if (!node)
        return;
    node->noNetworkSince = -1;
    node->missesInRow = 0;
    node->silentSince = -1;
    node->lastAnswered = sentAt;
    ++node->repliesInRow;
    if (node->health == Health::Unknown) {
        node->health = Health::Alive;
    } else if (node->health == Health::Silent && node->repliesInRow >= node->config.upAfter) {
        node->health = Health::Alive;
        // The losses of the failure itself say nothing of how it works now.
        node->window.clear();
        node->degraded = false;
        node->wellSince = -1;
    }
    addToWindow(*node, rttMs, now);
    evaluate(now);
}

void StateTracker::addMiss(int id, qint64 sentAt, qint64 now)
{
    addLoss(id, sentAt, now, false);
}

void StateTracker::addNoNetwork(int id, qint64 sentAt, qint64 now)
{
    addLoss(id, sentAt, now, true);
}

void StateTracker::addLoss(int id, qint64 sentAt, qint64 now, bool noNetwork)
{
    Node *node = outcomeOf(id, sentAt);
    if (!node)
        return;
    if (!noNetwork)
        node->noNetworkSince = -1;
    else if (node->noNetworkSince < 0)
        node->noNetworkSince = sentAt;
    node->repliesInRow = 0;
    if (node->silentSince < 0)
        node->silentSince = sentAt;
    ++node->missesInRow;
    if (node->missesInRow >= node->config.downAfter)
        node->health = Health::Silent;
    addToWindow(*node, -1, now);
    evaluate(now);
}

int StateTracker::lossesIn(const Node &node)
{
    return int(std::count_if(node.window.cbegin(), node.window.cend(),
                             [](double rtt) { return rtt < 0; }));
}

bool StateTracker::isLossy(const Node &node)
{
    // The losses are compared with a whole window: one of the first two
    // requests lost is not half of them.
    return lossesIn(node) * 100 > node.config.lossPercent * WINDOW_SIZE;
}

double StateTracker::slowAverage(const Node &node)
{
    const int answers = int(node.window.size()) - lossesIn(node);
    if (answers < MIN_ANSWERS_FOR_AVERAGE)
        return 0;
    double sum = 0;
    for (double rtt : node.window)
        sum += std::max(rtt, 0.0);
    const double average = sum / answers;
    return average > node.config.slowMs ? average : 0;
}

void StateTracker::addToWindow(Node &node, double rttMs, qint64 now)
{
    node.window.append(rttMs);
    if (node.window.size() > WINDOW_SIZE)
        node.window.removeFirst();

    const bool bad = isLossy(node) || slowAverage(node) > 0;

    if (bad) {
        node.degraded = true;
        node.wellSince = -1;
    } else if (node.degraded) {
        if (node.wellSince < 0)
            node.wellSince = now;
        if (now - node.wellSince >= node.config.recoverMs)
            node.degraded = false;
    }
}

NodeStats StateTracker::stats(int id, qint64 now) const
{
    NodeStats stats;
    const auto it = m_nodes.constFind(id);
    if (it == m_nodes.constEnd())
        return stats;
    stats.stateAgeMs = now - it->stateSince;
    if (it->window.isEmpty())
        return stats;

    stats.lastRtt = it->window.last();
    const int losses = lossesIn(*it);
    stats.lossPercent = losses * 100 / int(it->window.size());
    const int answers = int(it->window.size()) - losses;
    if (answers == 0)
        return stats;
    double sum = 0;
    for (double rtt : it->window) {
        if (rtt < 0)
            continue;
        sum += rtt;
        stats.minRtt = stats.minRtt < 0 ? rtt : std::min(stats.minRtt, rtt);
        stats.maxRtt = std::max(stats.maxRtt, rtt);
    }
    stats.averageRtt = sum / answers;
    return stats;
}

StateReason StateTracker::reason(int id) const
{
    StateReason reason;
    const auto it = m_nodes.constFind(id);
    if (it == m_nodes.constEnd())
        return reason;
    switch (it->state) {
    case NodeState::Degraded:
        if (isLossy(*it))
            reason.lossPercent = lossesIn(*it) * 100 / int(it->window.size());
        reason.slowRttMs = qRound(slowAverage(*it));
        break;
    case NodeState::Down:
        if (it->noNetworkSince >= 0)
            reason.noRoute = true;
        else
            reason.misses = it->missesInRow;
        break;
    case NodeState::LikelyDown:
        reason.silentBehind = true;
        break;
    case NodeState::Unreachable:
        for (int before = it->parent; before != NO_NODE;) {
            const auto node = m_nodes.constFind(before);
            if (node->state == NodeState::Down || node->state == NodeState::LikelyDown) {
                reason.behind = before;
                break;
            }
            before = node->parent;
        }
        break;
    case NodeState::Unknown:
    case NodeState::NotChecked:
    case NodeState::Up:
        break;
    }
    return reason;
}

QList<int> StateTracker::takeChanged()
{
    const QList<int> changed = m_changed.values();
    m_changed.clear();
    return changed;
}

void StateTracker::setState(int id, Node &node, NodeState state, qint64 now)
{
    if (state == node.state)
        return;
    node.state = state;
    node.stateSince = now;
    m_changed.insert(id);
}

void StateTracker::evaluate(qint64 now)
{
    bool heardAny = false;
    bool sentAny = false;
    // Some are still to be heard from, and no node has missed enough of what
    // could not leave: one without a route is no lost network.
    bool awaiting = false;
    bool silentUnsent = false;
    qint64 lostAt = -1;
    for (const Node &node : std::as_const(m_nodes))
        lostAt = std::max(lostAt, node.noNetworkSince);
    for (const Node &node : std::as_const(m_nodes)) {
        heardAny = heardAny || node.heard;
        // One asked seldom may tell only of the time before the network was
        // lost.
        const bool current =
            node.config.intervalMs <= m_config.intervalMs || node.lastSent >= lostAt;
        sentAny = sentAny || (node.heard && node.noNetworkSince < 0 && current);
        // Not one asked seldom: the loss of the network is told soon.
        awaiting = awaiting
                   || (isAwaited(node) && node.config.intervalMs <= m_config.intervalMs);
        silentUnsent =
            silentUnsent || (node.noNetworkSince >= 0 && node.health == Health::Silent);
    }
    m_online = sentAny || !heardAny || (m_online && awaiting && !silentUnsent);

    for (auto it = m_nodes.begin(); it != m_nodes.end(); ++it) {
        Node &node = it.value();
        if (!m_online) {
            forget(node);
            setState(it.key(), node, stateOfNothingKnown(node.hasAddress), now);
            continue;
        }
        const NodeState state =
            node.hasAddress ? stateWithAddress(node, now) : stateWithoutAddress(node, now);
        if (state != NodeState::Unreachable)
            node.pathOpenSince = -1;
        setState(it.key(), node, state, now);
    }
}

NodeState StateTracker::stateWithAddress(Node &node, qint64 now) const
{
    if (node.health == Health::Unknown)
        return NodeState::Unknown;
    if (node.health == Health::Alive)
        return node.degraded ? NodeState::Degraded : NodeState::Up;
    // Its own failure stays its own, whatever falls before it later.
    if (node.state == NodeState::Down)
        return node.state;
    switch (pathTo(node, node.silentSince)) {
    case Path::Blocked:
        node.pathOpenSince = -1;
        return NodeState::Unreachable;
    case Path::Pending:
        return node.state;
    case Path::Open:
        break;
    }
    return fallenState(node, NodeState::Down, now);
}

NodeState StateTracker::stateWithoutAddress(Node &node, qint64 now) const
{
    const QList<int> witnesses = heardWitnesses(node);
    bool allSilent = witnesses.size() > 1 && !hasAwaitedWitness(node);
    qint64 since = 0;
    for (int id : witnesses) {
        const Node &witness = *m_nodes.constFind(id);
        if (witness.health == Health::Alive)
            return NodeState::NotChecked;
        allSilent = allSilent && witness.health == Health::Silent;
        since = std::max(since, witness.silentSince);
    }
    if (allSilent && node.state == NodeState::LikelyDown)
        return node.state;
    switch (pathTo(node, since)) {
    case Path::Blocked:
        node.pathOpenSince = -1;
        return NodeState::Unreachable;
    case Path::Pending:
        return node.state;
    case Path::Open:
        break;
    }
    return allSilent ? fallenState(node, NodeState::LikelyDown, now) : NodeState::NotChecked;
}

NodeState StateTracker::fallenState(Node &node, NodeState fallen, qint64 now) const
{
    if (node.state == NodeState::Unreachable) {
        if (node.pathOpenSince < 0)
            node.pathOpenSince = now;
        if (now - node.pathOpenSince < node.graceMs)
            return node.state;
    }
    return fallen;
}

QList<int> StateTracker::heardWitnesses(const Node &node) const
{
    QList<int> heard;
    for (int id : node.witnesses) {
        if (m_nodes.constFind(id)->heard)
            heard.append(id);
    }
    return heard;
}

bool StateTracker::hasAwaitedWitness(const Node &node) const
{
    return std::any_of(node.witnesses.cbegin(), node.witnesses.cend(),
                       [this](int id) { return isAwaited(*m_nodes.constFind(id)); });
}

bool StateTracker::isAliveSince(const Node &node, qint64 since) const
{
    return node.health == Health::Alive && node.missesInRow == 0 && node.lastAnswered >= since;
}

StateTracker::Path StateTracker::pathTo(const Node &node, qint64 since) const
{
    for (int id = node.parent; id != NO_NODE; id = m_nodes.constFind(id)->parent) {
        const Node &before = *m_nodes.constFind(id);
        if (before.hasAddress) {
            // One that is not asked, its name not found, tells nothing: look
            // past it.
            if (isAwaited(before))
                return Path::Pending;
            if (!before.heard)
                continue;
            if (before.health == Health::Silent)
                return Path::Blocked;
            return isAliveSince(before, since) ? Path::Open : Path::Pending;
        }
        // With a single witness it cannot be told which of the two fell.
        const QList<int> witnesses = heardWitnesses(before);
        const bool awaited = hasAwaitedWitness(before);
        if (witnesses.size() < 2 && !awaited)
            continue;
        bool allSilent = !awaited;
        for (int witnessId : witnesses) {
            const Node &witness = *m_nodes.constFind(witnessId);
            if (isAliveSince(witness, since))
                return Path::Open;
            allSilent = allSilent && witness.health == Health::Silent;
        }
        return allSilent ? Path::Blocked : Path::Pending;
    }
    return Path::Open;
}

} // namespace pingala
