#pragma once

#include "networkmap.h"
#include "nodestate.h"
#include "statetracker.h"

#include <QGraphicsScene>
#include <QHash>
#include <QList>
#include <QSet>

namespace pingala {

class LinkItem;
class NodeItem;

// The drawing of a map.
class MapScene : public QGraphicsScene
{
    Q_OBJECT

public:
    explicit MapScene(QObject *parent = nullptr);

    // Replaces what is shown; every node starts in its initial state.
    void setMap(const NetworkMap &map);
    // The same for an edited map: the addresses shown stay shown.
    void updateMap(const NetworkMap &map);
    // Repaints the node and its link towards the root. Ignores a number that
    // is not on the map.
    void setNodeState(int id, pingala::NodeState state) { setNodeState(id, state, state); }
    // The same for a node shown otherwise than its own state says, as a pill
    // is; the link keeps the node's own.
    void setNodeState(int id, pingala::NodeState state, pingala::NodeState shown);

    void setNodeStats(int id, const NodeStats &stats);
    QList<int> nodeIds() const { return m_nodes.keys(); }

    // The nodes that blink, in this map and the next ones, and whether they
    // are dim now.
    void setBlinking(const QSet<int> &ids);
    void setDim(bool dim);

    // Shows the address of the node drawn at 'position', or hides it again.
    void toggleAddressAt(const QPointF &position);
    // All addresses, in this map and the next ones, while this is on; clicks
    // count for nothing then.
    void setAllAddressesShown(bool shown);
    bool isAddressShown(int id) const 
    {
        return m_allAddressesShown || m_shownAddresses.contains(id);
    }

    // The nodes a click on which leads to another map; until the next map.
    void setDoors(const QSet<int> &ids) { m_doors = ids; }
    // The door drawn at 'position'; NO_NODE when there is none.
    int doorAt(const QPointF &position) const;

    // The part of the scene the map takes; empty for an empty map.
    QRectF contentRect() const { return m_contentRect; }

private:
    void showBlinking();

    QHash<int, NodeItem *> m_nodes;
    // By the number of the link's end that is farther from the root.
    QHash<int, LinkItem *> m_links;
    QSet<int> m_shownAddresses;
    bool m_allAddressesShown = false;
    QSet<int> m_doors;
    QSet<int> m_blinking;
    bool m_dim = false;
    QRectF m_contentRect;
};

} // namespace pingala
