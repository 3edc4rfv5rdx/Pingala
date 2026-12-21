#include "nodestate.h"

namespace pingala {

NodeState initialState(const MapNode &node)
{
    return node.host.isEmpty() ? NodeState::NotChecked : NodeState::Unknown;
}

StateCounts countStates(const NetworkMap &map, const QHash<int, NodeState> &states)
{
    StateCounts counts;
    for (const MapNode &node : map.nodes) {
        if (node.maintenance)
            continue;
        switch (states.value(node.id)) {
        case NodeState::Up:
            ++counts.up;
            break;
        case NodeState::Degraded:
            ++counts.degraded;
            break;
        case NodeState::Down:
        case NodeState::LikelyDown:
            ++counts.down;
            break;
        case NodeState::Unknown:
        case NodeState::NotChecked:
        case NodeState::Unreachable:
            break;
        }
    }
    return counts;
}

NodeState gatheredState(NodeState own, const QList<NodeState> &behind)
{
    // One with no address takes the state of what is behind it.
    if (own != NodeState::Up && own != NodeState::Degraded && own != NodeState::NotChecked)
        return own;
    NodeState gathered = own;
    for (NodeState state : behind) {
        if (state == NodeState::Down || state == NodeState::LikelyDown)
            return NodeState::Down;
        if (state == NodeState::Degraded)
            gathered = NodeState::Degraded;
        else if (state == NodeState::Up && gathered == NodeState::NotChecked)
            gathered = NodeState::Up;
    }
    return gathered;
}

NodeState linkState(NodeState own, const QList<NodeState> &behind)
{
    if (own != NodeState::NotChecked)
        return own;
    for (NodeState state : behind) {
        if (state == NodeState::Up || state == NodeState::Degraded)
            return NodeState::Up;
    }
    return own;
}

} // namespace pingala
