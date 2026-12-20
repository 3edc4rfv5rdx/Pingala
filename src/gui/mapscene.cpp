#include "mapscene.h"

#include "mapitems.h"
#include "theme.h"

namespace netmon {

namespace {

// What is drawn over what.
const double AREA_LAYER = 0.0;
const double LINK_LAYER = 1.0;
const double NODE_LAYER = 2.0;

// Empty room around the map, so that any part of it can be moved to the
// middle of the view.
const double SCENE_MARGIN = 4000.0;

} // namespace

MapScene::MapScene(QObject *parent)
    : QGraphicsScene(parent)
{
    setBackgroundBrush(color::BACKGROUND);
}

void MapScene::setMap(const NetworkMap &map)
{
    clear();
    m_nodes.clear();
    m_links.clear();
    m_shownAddresses.clear();

    for (const MapArea &area : map.areas) {
        AreaItem *item = new AreaItem(area);
        item->setZValue(AREA_LAYER);
        addItem(item);
    }
    for (const MapNode &node : map.nodes) {
        NodeItem *item = new NodeItem(node);
        item->setZValue(NODE_LAYER);
        addItem(item);
        m_nodes.insert(node.id, item);
    }
    const QHash<int, int> parents = nodeParents(map);
    for (const MapLink &link : map.links) {
        const NodeItem *from = m_nodes.value(link.from);
        const NodeItem *to = m_nodes.value(link.to);
        if (!from || !to)
            continue;
        const int farEnd = parents.value(link.from) == link.to ? link.from : link.to;
        LinkItem *item = new LinkItem(from->pos(), to->pos(), link.label);
        item->setState(m_nodes.value(farEnd)->state());
        item->setZValue(LINK_LAYER);
        addItem(item);
        m_links.insert(farEnd, item);
    }

    m_contentRect = items().isEmpty() ? QRectF() : itemsBoundingRect();
    setSceneRect(m_contentRect.adjusted(-SCENE_MARGIN, -SCENE_MARGIN, SCENE_MARGIN, SCENE_MARGIN));
}

void MapScene::setNodeState(int id, NodeState state)
{
    if (NodeItem *node = m_nodes.value(id))
        node->setState(state);
    if (LinkItem *link = m_links.value(id))
        link->setState(state);
}

void MapScene::toggleAddressAt(const QPointF &position)
{
    for (auto it = m_nodes.cbegin(); it != m_nodes.cend(); ++it) {
        if (!it.value()->sceneBoundingRect().contains(position))
            continue;
        const bool shown = !m_shownAddresses.remove(it.key());
        if (shown)
            m_shownAddresses.insert(it.key());
        it.value()->setAddressShown(shown);
        return;
    }
}

void MapScene::setNodeStats(int id, const NodeStats &stats)
{
    if (NodeItem *node = m_nodes.value(id))
        node->setStats(stats);
}

} // namespace netmon
