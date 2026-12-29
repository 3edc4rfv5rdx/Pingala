#include "mapscene.h"

#include "mapedit.h"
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
// Over the nodes the map brings under it.
const double UPLINK_LAYER = 3.0;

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
    m_markItems.clear();
    m_doors.clear();
    m_frames.clear();
    m_map = map;
    m_uplink = uplinkNode(map);
    m_parents = nodeParents(map);

    const double scale = map.itemScale();
    drawFrames();
    for (const MapArea &area : map.areas) {
        AreaTitleItem *title = new AreaTitleItem(area, scale);
        title->setZValue(AREA_TITLE_LAYER);
        addItem(title);
    }
    QHash<int, int> parts; // how many each node has
    for (const MapNode &node : map.nodes)
        ++parts[node.partOf];
    for (const MapNode &node : map.nodes) {
        NodeItem *item = new NodeItem(node, parts.value(node.id));
        item->setZValue(node.id == m_uplink ? UPLINK_LAYER : NODE_LAYER);
        item->setScale(scale);
        item->setAddressShown(m_allAddressesShown);
        addItem(item);
        m_nodes.insert(node.id, item);
    }
    for (const MapLink &link : map.links)
        drawLink(link);
    drawMarks();
    measure();
    showBlinking();
}

void MapScene::drawMarks()
{
    const double scale = m_map.itemScale();
    QHash<int, int> counts; // of the marks of each node
    for (const SceneMark &mark : std::as_const(m_marks))
        ++counts[mark.node];
    QHash<int, int> drawn;
    for (const SceneMark &mark : std::as_const(m_marks)) {
        const int index = nodeIndex(m_map, mark.node);
        if (index < 0) {
            m_markItems.append(nullptr);
            continue;
        }
        const MapNode &node = m_map.nodes.at(index);
        // One under another, their middle at that of the node.
        const double offset =
            (drawn[mark.node]++ - (counts.value(mark.node) - 1) / 2.0) * MarkItem::STEP * scale;
        MarkItem *item = new MarkItem(mark.text, offset, scale);
        item->setPos(node.position + QPointF(nodeDrawingRect(node).right() * scale, 0));
        item->setZValue(NODE_LAYER);
        addItem(item);
        m_markItems.append(item);
    }
}

void MapScene::setMarkState(int mark, NodeState state)
{
    if (MarkItem *item = m_markItems.value(mark))
        item->setState(state);
}

int MapScene::markAt(const QPointF &position) const
{
    for (int i = 0; i < int(m_markItems.size()); ++i) {
        if (m_markItems.at(i) && m_markItems.at(i)->isAt(position))
            return i;
    }
    return -1;
}

void MapScene::measure()
{
    QSet<const QGraphicsItem *> apart = {m_nodes.value(m_uplink)};
    if (m_uplinkLinesShown) {
        for (const MapLink &link : std::as_const(m_map.links)) {
            if (isOfUplink(link))
                apart.insert(m_links.value(farEnd(link)));
        }
    }
    m_contentRect = QRectF();
    const QList<QGraphicsItem *> all = items();
    for (const QGraphicsItem *item : all) {
        if (!apart.contains(item))
            m_contentRect |= item->sceneBoundingRect();
    }
}

void MapScene::setUplinkLinesShown(bool shown)
{
    if (shown == m_uplinkLinesShown)
        return;
    m_uplinkLinesShown = shown;
    drawUplinkLinks();
    measure();
}

void MapScene::setThinLinks(bool thin)
{
    m_thinLinks = thin;
    for (LinkItem *link : std::as_const(m_links))
        link->setThinWhenUp(thin);
}

void MapScene::drawUplinkLinks()
{
    const QList<MapLink> links = m_map.links;
    for (const MapLink &link : links) {
        if (isOfUplink(link))
            drawLink(link);
    }
    drawFrames();
}

int MapScene::farEnd(const MapLink &link) const
{
    return m_parents.value(link.from) == link.to ? link.from : link.to;
}

bool MapScene::isOfUplink(const MapLink &link) const
{
    return m_uplink != NO_NODE && (link.from == m_uplink || link.to == m_uplink);
}

void MapScene::drawFrames()
{
    qDeleteAll(m_frames);
    m_frames.clear();
    QList<QLineF> lines;
    for (const MapLink &link : std::as_const(m_map.links)) {
        if (isOfUplink(link) && !m_uplinkLinesShown)
            continue; // an arrow
        lines += piecesOf(visibleLink(m_map, link));
    }
    for (const MapArea &area : std::as_const(m_map.areas)) {
        AreaItem *frame = new AreaItem(area, lines, m_map.itemScale());
        frame->setZValue(AREA_LAYER);
        addItem(frame);
        m_frames.append(frame);
    }
}

void MapScene::drawLink(const MapLink &link)
{
    if (!m_nodes.contains(link.from) || !m_nodes.contains(link.to))
        return;
    const int end = farEnd(link);
    const LinkItem *before = m_links.take(end);
    const NodeState state = before ? before->state() : m_nodes.value(end)->state();
    delete before;
    const double scale = m_map.itemScale();
    LinkItem *item = nullptr;
    if (isOfUplink(link) && !m_uplinkLinesShown) {
        const int node = nodeIndex(m_map, link.from == m_uplink ? link.to : link.from);
        item = new LinkItem(uplinkArrow(m_map, m_map.nodes.at(node)), link, scale, {},
                            LinkItem::Look::Arrow);
    } else {
        const QList<QPointF> visible = visibleLink(m_map, link);
        item = new LinkItem(visible, link, scale, passedAreas(m_map, link, visible),
                            isOfUplink(link) ? LinkItem::Look::Thin : LinkItem::Look::Line);
    }
    item->setState(state);
    item->setNoAlarm(m_map.nodes.at(nodeIndex(m_map, end)).noAlarm);
    item->setThinWhenUp(m_thinLinks);
    item->setZValue(LINK_LAYER);
    addItem(item);
    m_links.insert(end, item);
}

QRectF MapScene::uplinkRect() const
{
    const NodeItem *node = m_nodes.value(m_uplink);
    if (!node)
        return QRectF();
    const QRectF drawn = node->drawnRect();
    return QRectF(drawn.topLeft() * node->scale(), drawn.size() * node->scale());
}

void MapScene::placeUplink(const QPointF &position)
{
    NodeItem *item = m_nodes.value(m_uplink);
    if (!item || item->pos() == position)
        return;
    item->setPos(position);
    m_map.nodes[nodeIndex(m_map, m_uplink)].position = position;
    if (m_uplinkLinesShown)
        drawUplinkLinks();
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
    measure();
}

int MapScene::nodeAt(const QPointF &position) const
{
    // The room round one node reaches over its neighbours, as over the parts of
    // one body: the nearest is meant, and of equal ones the last, drawn on top.
    int nearest = NO_NODE;
    double least = 0;
    for (const MapNode &node : m_map.nodes) {
        const NodeItem *item = m_nodes.value(node.id);
        if (!item || !item->sceneBoundingRect().contains(position))
            continue;
        const double distance = item->distanceTo(position);
        if (nearest == NO_NODE || distance <= least) {
            nearest = node.id;
            least = distance;
        }
    }
    return nearest;
}

int MapScene::doorAt(const QPointF &position) const
{
    // The way back is over a pill at the same place.
    if (m_doors.contains(m_uplink) && nodeBounds(m_uplink).contains(position))
        return m_uplink;
    const int node = nodeAt(position);
    return m_doors.contains(node) ? node : NO_NODE;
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

QRectF MapScene::nodeBody(int id) const
{
    const NodeItem *node = m_nodes.value(id);
    return node ? node->bodyOnMap() : QRectF();
}

void MapScene::setNodeOrigin(int id, const QString &origin)
{
    if (NodeItem *node = m_nodes.value(id))
        node->setOrigin(origin);
}

void MapScene::setNodeStats(int id, const NodeStats &stats)
{
    if (NodeItem *node = m_nodes.value(id))
        node->setStats(stats);
}

} // namespace pingala
