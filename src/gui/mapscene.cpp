#include "mapscene.h"

#include "mapitems.h"
#include "theme.h"

#include <utility>

namespace pingala {

namespace {

// What is drawn over what.
const double AREA_LAYER = 0.0;
const double LINK_LAYER = 1.0;
// Over the links, which it cuts, under the nodes.
const double AREA_TITLE_LAYER = 1.5;
const double NODE_LAYER = 2.0;

// Empty room around the largest map, so that any part of it can be moved to
// the middle of the view.
const double SCENE_MARGIN = 4000.0;

} // namespace

MapScene::MapScene(QObject *parent)
    : QGraphicsScene(parent)
{
    setBackgroundBrush(color::BACKGROUND);
    // The same for every map: the view must not shift while one is edited.
    const double reach = MAX_COORDINATE + SCENE_MARGIN;
    setSceneRect(-reach, -reach, 2 * reach, 2 * reach);
    // An edited map is drawn anew at every step of a drag.
    setItemIndexMethod(QGraphicsScene::NoIndex);
}

void MapScene::setMap(const NetworkMap &map)
{
    clear();
    m_nodes.clear();
    m_links.clear();
    m_doors.clear();

    const double scale = map.itemScale();
    QList<QLineF> lines;
    for (const MapLink &link : map.links) {
        const QLineF line = visibleLink(map, link);
        if (!line.isNull())
            lines.append(line);
    }
    for (const MapArea &area : map.areas) {
        AreaItem *frame = new AreaItem(area, lines, scale);
        frame->setZValue(AREA_LAYER);
        addItem(frame);
        AreaTitleItem *title = new AreaTitleItem(area, scale);
        title->setZValue(AREA_TITLE_LAYER);
        addItem(title);
    }
    QHash<int, int> parts; // how many each node has
    for (const MapNode &node : map.nodes)
        ++parts[node.partOf];
    for (const MapNode &node : map.nodes) {
        NodeItem *item = new NodeItem(node, parts.value(node.id));
        item->setZValue(NODE_LAYER);
        item->setScale(scale);
        item->setAddressShown(m_allAddressesShown);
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
        const QLineF visible = visibleLink(map, link);
        LinkItem *item =
            new LinkItem(visible, link, scale, passedAreas(map, link, visible));
        item->setState(m_nodes.value(farEnd)->state());
        item->setZValue(LINK_LAYER);
        addItem(item);
        m_links.insert(farEnd, item);
    }

    showBlinking();
    m_contentRect = items().isEmpty() ? QRectF() : itemsBoundingRect();
}

void MapScene::setBlinking(const QSet<int> &ids)
{
    m_blinking = ids;
    showBlinking();
}

void MapScene::setDim(bool dim)
{
    m_dim = dim;
    showBlinking();
}

void MapScene::showBlinking()
{
    for (auto it = m_nodes.cbegin(); it != m_nodes.cend(); ++it)
        it.value()->setDim(m_dim && m_blinking.contains(it.key()));
}

void MapScene::setNodeState(int id, NodeState state, NodeState shown, NodeState linkShown)
{
    if (NodeItem *node = m_nodes.value(id))
        node->setState(state, shown);
    if (LinkItem *link = m_links.value(id))
        link->setState(linkShown);
}

void MapScene::setAllAddressesShown(bool shown)
{
    m_allAddressesShown = shown;
    for (NodeItem *node : std::as_const(m_nodes))
        node->setAddressShown(shown);
}

int MapScene::nodeAt(const QPointF &position) const
{
    // A part first: the texts of its whole go round it.
    for (const bool parts : {true, false}) {
        for (auto it = m_nodes.cbegin(); it != m_nodes.cend(); ++it) {
            if (it.value()->isPart() == parts
                && it.value()->sceneBoundingRect().contains(position))
                return it.key();
        }
    }
    return NO_NODE;
}

int MapScene::doorAt(const QPointF &position) const
{
    for (int id : m_doors) {
        const NodeItem *node = m_nodes.value(id);
        if (node && node->sceneBoundingRect().contains(position))
            return id;
    }
    return NO_NODE;
}

QString MapScene::nodeText(int id) const
{
    const NodeItem *node = m_nodes.value(id);
    return node ? node->toolTip() : QString();
}

QRectF MapScene::nodeBounds(int id) const
{
    const NodeItem *node = m_nodes.value(id);
    return node ? node->sceneBoundingRect() : QRectF();
}

void MapScene::setNodeStats(int id, const NodeStats &stats)
{
    if (NodeItem *node = m_nodes.value(id))
        node->setStats(stats);
}

} // namespace pingala
