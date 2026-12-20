#include "nodestate.h"

namespace netmon {

NodeState initialState(const MapNode &node)
{
    return node.host.isEmpty() ? NodeState::NotChecked : NodeState::Unknown;
}

} // namespace netmon
