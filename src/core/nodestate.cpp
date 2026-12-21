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

} // namespace pingala
