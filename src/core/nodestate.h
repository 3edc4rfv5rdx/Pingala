#pragma once

#include "networkmap.h"

#include <QHash>
#include <QList>

namespace pingala {

enum class NodeState {
    Unknown,     // not known yet: the program has just started
    NotChecked,  // has no address, and no reason for an alarm
    Up,
    Degraded,    // answers, but with losses or slowly
    Down,
    LikelyDown,  // has no address, and everything behind it went silent
    Unreachable, // silent, but behind a node that is down
};

// The state of a node nothing has been heard of yet.
NodeState initialState(const MapNode &node);

struct StateCounts
{
    int up = 0;
    int degraded = 0;
    int down = 0;
};
// Counts what is an alarm as down: not the nodes behind one that is down, and
// nothing of those under maintenance.
StateCounts countStates(const NetworkMap &map, const QHash<int, NodeState> &states);

// What a node leading to branches shows: its own state, unless it answers,
// or has no address, and something behind it is down, or answers badly; with
// no address it is up when something behind it is.
NodeState gatheredState(NodeState own, const QList<NodeState> &behind);
// What the link to such a node shows: its own state, as what falls deep
// behind it is no matter of the line; with no address it is up when
// something behind it answers.
NodeState linkState(NodeState own, const QList<NodeState> &behind);

} // namespace pingala
