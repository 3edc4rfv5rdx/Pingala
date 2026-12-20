#pragma once

#include "networkmap.h"

namespace netmon {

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

} // namespace netmon
