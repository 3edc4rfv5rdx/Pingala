#include "mapedit.h"

#include <QHash>
#include <QRegularExpression>
#include <QUuid>

#include <algorithm>
#include <cmath>
#include <utility>

namespace pingala {

namespace {

// "10.0.0.5" without its last number, "10.0.0.", for the copy to be given
// its own; of a name, or anything else, nothing.
QString addressStart(const QString &host)
{
    static const QRegularExpression ipv4{QStringLiteral(R"(^\s*(\d+\.\d+\.\d+\.)\d+\s*$)")};
    const QRegularExpressionMatch match = ipv4.match(host);
    return match.hasMatch() ? match.captured(1) : QString();
}

// The node of the same part of the map that nodeParents() puts at its top.
int topOf(const QHash<int, int> &parents, int id)
{
    while (parents.value(id) != NO_NODE)
        id = parents.value(id);
    return id;
}

// Whether one of the part of the map under 'top' is linked by a mark.
bool hasMark(const NetworkMap &map, const QHash<int, int> &parents, int top)
{
    return std::any_of(map.nodes.cbegin(), map.nodes.cend(), [&](const MapNode &node) {
        return !node.markTo.isEmpty() && topOf(parents, node.id) == top;
    });
}

// A map has one way back.
bool isCopied(const MapNode &node, const MapSelection &parts)
{
    return parts.nodes.contains(node.id) && node.kind != NodeKind::Uplink;
}

// Room round the middle of a node for its drawing and texts.
constexpr double NODE_ROOM = 40.0;

// The frame of these nodes and areas; null when there are none.
QRectF frameOf(const NetworkMap &map, const MapSelection &parts)
{
    QRectF frame;
    for (const MapNode &node : map.nodes) {
        if (parts.nodes.contains(node.id))
            frame |= QRectF(node.position - QPointF(NODE_ROOM, NODE_ROOM),
                            QSizeF(2 * NODE_ROOM, 2 * NODE_ROOM));
    }
    for (int i = 0; i < int(map.areas.size()); ++i) {
        if (parts.areas.contains(i))
            frame |= map.areas.at(i).rect;
    }
    return frame;
}

} // namespace

bool MapSelection::contains(const MapSelection &other) const
{
    return nodes.contains(other.nodes) && links.contains(other.links)
           && areas.contains(other.areas);
}

void MapSelection::add(const MapSelection &other)
{
    nodes.unite(other.nodes);
    links.unite(other.links);
    areas.unite(other.areas);
}

void MapSelection::remove(const MapSelection &other)
{
    nodes.subtract(other.nodes);
    links.subtract(other.links);
    areas.subtract(other.areas);
}

bool operator==(const MapSelection &a, const MapSelection &b)
{
    return a.nodes == b.nodes && a.links == b.links && a.areas == b.areas;
}

int nodeIndex(const NetworkMap &map, int id)
{
    for (int i = 0; i < int(map.nodes.size()); ++i) {
        if (map.nodes.at(i).id == id)
            return i;
    }
    return -1;
}

int uplinkNode(const NetworkMap &map)
{
    for (const MapNode &node : map.nodes) {
        if (node.kind == NodeKind::Uplink)
            return node.id;
    }
    return NO_NODE;
}

bool hasOnlyWayBack(const NetworkMap &map)
{
    return uplinkNode(map) != NO_NODE
           && std::all_of(map.nodes.cbegin(), map.nodes.cend(), [](const MapNode &node) {
                  return node.kind == NodeKind::Uplink || node.isShortcut();
              });
}

QString ensureKey(MapNode &node)
{
    if (node.key.isEmpty())
        node.key = QUuid::createUuid().toString(QUuid::WithoutBraces);
    return node.key;
}

bool canHaveShortcut(const NetworkMap &map, int id)
{
    const int index = nodeIndex(map, id);
    if (index < 0)
        return false;
    const MapNode &node = map.nodes.at(index);
    return node.kind != NodeKind::Uplink && node.branch == NO_BRANCH && !node.isShortcut();
}

int addShortcut(NetworkMap &map, int id, const QPointF &position)
{
    if (!canHaveShortcut(map, id))
        return NO_NODE;
    MapNode &original = map.nodes[nodeIndex(map, id)];
    ensureKey(original);
    MapNode shortcut;
    shortcut.name = original.name;
    shortcut.kind = original.kind;
    shortcut.shortcutOf = original.key;
    shortcut.position = position;
    return addNode(map, shortcut);
}

bool hasParts(const NetworkMap &map, int id)
{
    return std::any_of(map.nodes.cbegin(), map.nodes.cend(),
                       [id](const MapNode &node) { return node.partOf == id; });
}

bool canLeadToBranch(const NetworkMap &map, int id)
{
    const int index = nodeIndex(map, id);
    if (index < 0)
        return false;
    const MapNode &node = map.nodes.at(index);
    if (node.branch != NO_BRANCH || node.partOf != NO_NODE || node.kind == NodeKind::Uplink
        || node.isShortcut() || node.kind == NodeKind::Ilo || node.kind == NodeKind::Interface)
        return false;
    return !hasParts(map, id);
}

bool canBeOfKind(const NetworkMap &map, int id, NodeKind kind)
{
    const int index = nodeIndex(map, id);
    if (index < 0)
        return false;
    const MapNode &node = map.nodes.at(index);
    if (node.kind == kind)
        return true;
    if (node.branch != NO_BRANCH)
        return false;
    // A node with shortcuts is no way back: that one is not the node watched.
    return kind != NodeKind::Uplink
           || (uplinkNode(map) == NO_NODE && !hasParts(map, id) && node.key.isEmpty()
               && node.markTo.isEmpty());
}

bool hasCopyable(const NetworkMap &map, const MapSelection &parts)
{
    return !parts.areas.isEmpty()
           || std::any_of(map.nodes.cbegin(), map.nodes.cend(), [&parts](const MapNode &node) {
                  return isCopied(node, parts);
              });
}

int addNode(NetworkMap &map, MapNode node)
{
    QSet<int> used;
    for (const MapNode &other : std::as_const(map.nodes))
        used.insert(other.id);
    // Small even when the file holds huge numbers.
    node.id = int(used.size()) + 1;
    while (used.contains(node.id))
        ++node.id;
    // A shortcut is the root only while there is nothing else.
    const int root = nodeIndex(map, map.root);
    if (root < 0 || (map.nodes.at(root).isShortcut() && !node.isShortcut()))
        map.root = node.id;
    map.nodes.append(node);
    return node.id;
}

bool canLink(const NetworkMap &map, int from, int to)
{
    const int first = nodeIndex(map, from);
    const int second = nodeIndex(map, to);
    if (first < 0 || second < 0 || map.nodes.at(first).isShortcut()
        || map.nodes.at(second).isShortcut())
        return false;
    const QHash<int, int> parents = nodeParents(map);
    const int fromTop = topOf(parents, from);
    const int toTop = topOf(parents, to);
    if (fromTop == toTop)
        return false;
    const bool fromMarked = hasMark(map, parents, fromTop);
    const bool toMarked = hasMark(map, parents, toTop);
    const int rootTop = topOf(parents, map.root);
    return !(fromMarked && (toMarked || toTop == rootTop))
           && !(toMarked && fromTop == rootTop);
}

void removeParts(NetworkMap &map, const MapSelection &parts)
{
    QSet<QString> goneKeys;
    for (const MapNode &node : std::as_const(map.nodes)) {
        if (parts.nodes.contains(node.id) && !node.key.isEmpty())
            goneKeys.insert(node.key);
    }
    QList<MapNode> nodes;
    for (const MapNode &node : std::as_const(map.nodes)) {
        if (!parts.nodes.contains(node.id) && !goneKeys.contains(node.shortcutOf))
            nodes.append(node);
    }
    QList<MapLink> links;
    for (int i = 0; i < int(map.links.size()); ++i) {
        const MapLink &link = map.links.at(i);
        if (!parts.links.contains(i) && !parts.nodes.contains(link.from)
            && !parts.nodes.contains(link.to))
            links.append(link);
    }
    QList<MapArea> areas;
    for (int i = 0; i < int(map.areas.size()); ++i) {
        if (!parts.areas.contains(i))
            areas.append(map.areas.at(i));
    }
    // A part whose whole is gone stays as a node of its own, and a mark that
    // led to a gone node goes with it.
    for (MapNode &node : nodes) {
        if (parts.nodes.contains(node.partOf))
            node.partOf = NO_NODE;
        if (goneKeys.contains(node.markTo)) {
            node.markTo.clear();
            node.markLabel.clear();
        }
    }
    map.nodes = nodes;
    map.links = links;
    map.areas = areas;
    if (nodeIndex(map, map.root) < 0) {
        const auto own = std::find_if(map.nodes.cbegin(), map.nodes.cend(),
                                      [](const MapNode &node) { return !node.isShortcut(); });
        map.root = own != map.nodes.cend()   ? own->id
                   : map.nodes.isEmpty()     ? NO_NODE
                                             : map.nodes.first().id;
    }
}

MapSelection withContents(const NetworkMap &map, const MapSelection &selection)
{
    MapSelection all = selection;
    for (int index : selection.areas) {
        const QRectF rect = map.areas.at(index).rect;
        for (const MapNode &node : map.nodes) {
            if (rect.contains(node.position))
                all.nodes.insert(node.id);
        }
        for (int i = 0; i < int(map.areas.size()); ++i) {
            if (rect.contains(map.areas.at(i).rect))
                all.areas.insert(i);
        }
    }
    return all;
}

MapSelection withHalves(const NetworkMap &map, const MapSelection &selection)
{
    MapSelection all = selection;
    for (const MapNode &node : map.nodes) {
        if (selection.nodes.contains(node.id) && node.partOf != NO_NODE)
            all.nodes.insert(node.partOf);
    }
    for (const MapNode &node : map.nodes) {
        if (all.nodes.contains(node.partOf))
            all.nodes.insert(node.id);
    }
    return all;
}

void moveParts(NetworkMap &map, const MapSelection &selected, QPointF delta)
{
    const MapSelection parts = withHalves(map, selected);
    // What the coordinates may still change by, in both directions.
    double left = -2.0 * MAX_COORDINATE;
    double right = 2.0 * MAX_COORDINATE;
    double up = left;
    double down = right;
    const auto limitBy = [&](const QPointF &point) {
        left = std::max(left, -MAX_COORDINATE - point.x());
        right = std::min(right, MAX_COORDINATE - point.x());
        up = std::max(up, -MAX_COORDINATE - point.y());
        down = std::min(down, MAX_COORDINATE - point.y());
    };
    for (const MapNode &node : std::as_const(map.nodes)) {
        if (parts.nodes.contains(node.id))
            limitBy(node.position);
    }
    for (int i = 0; i < int(map.areas.size()); ++i) {
        if (parts.areas.contains(i))
            limitBy(map.areas.at(i).rect.topLeft());
    }
    const auto goesWhole = [&parts](const MapLink &link) {
        return parts.nodes.contains(link.from) && parts.nodes.contains(link.to);
    };
    for (const MapLink &link : std::as_const(map.links)) {
        if (goesWhole(link))
            std::for_each(link.bends.cbegin(), link.bends.cend(), limitBy);
    }
    delta = QPointF(std::clamp(delta.x(), left, right), std::clamp(delta.y(), up, down));

    for (MapNode &node : map.nodes) {
        if (parts.nodes.contains(node.id))
            node.position += delta;
    }
    for (int i = 0; i < int(map.areas.size()); ++i) {
        if (parts.areas.contains(i))
            map.areas[i].rect.translate(delta);
    }
    for (MapLink &link : map.links) {
        if (!goesWhole(link))
            continue;
        for (QPointF &bend : link.bends)
            bend += delta;
    }
}

MapSelection copyParts(NetworkMap &map, const MapSelection &parts, const QPointF &delta)
{
    MapSelection copies;
    QHash<int, int> numbers; // of the copies, by those of the originals
    const QList<MapNode> nodes = map.nodes;
    for (const MapNode &node : nodes) {
        if (!isCopied(node, parts))
            continue;
        // A branch has one way to it, and an address one node.
        MapNode copy = node;
        copy.branch = NO_BRANCH;
        copy.pillPercent = USUAL_ITEM_PERCENT;
        copy.host = addressStart(node.host);
        copy.key.clear(); // its shortcuts are those of the original
        const int id = addNode(map, copy);
        numbers.insert(node.id, id);
        copies.nodes.insert(id);
    }
    // A part copied with its whole is a part of the copy; alone, it is a
    // node of its own.
    for (MapNode &node : map.nodes) {
        if (copies.nodes.contains(node.id))
            node.partOf = numbers.value(node.partOf, NO_NODE);
    }
    const QList<MapLink> links = map.links;
    for (const MapLink &link : links) {
        if (!numbers.contains(link.from) || !numbers.contains(link.to))
            continue;
        copies.links.insert(int(map.links.size()));
        MapLink copy = link;
        copy.from = numbers.value(link.from);
        copy.to = numbers.value(link.to);
        map.links.append(copy);
    }
    // Hung where the originals hang.
    const QHash<int, int> parents = nodeParents(map);
    for (const MapLink &link : links) {
        for (const int end : {link.from, link.to}) {
            const int other = end == link.from ? link.to : link.from;
            if (numbers.contains(end) && !numbers.contains(other)
                && parents.value(end) == other) {
                MapLink copy = link;
                (end == link.from ? copy.from : copy.to) = numbers.value(end);
                copy.bends.clear(); // they are the way of the original
                map.links.append(copy);
            }
        }
    }
    const QList<MapArea> areas = map.areas;
    for (int i = 0; i < int(areas.size()); ++i) {
        if (!parts.areas.contains(i))
            continue;
        copies.areas.insert(int(map.areas.size()));
        map.areas.append(areas.at(i));
    }
    moveParts(map, copies, delta);
    return copies;
}

MapSelection movableParts(const NetworkMap &map, const MapSelection &selection)
{
    MapSelection parts = withHalves(map, withContents(map, selection));
    parts.links.clear();
    parts.nodes.remove(uplinkNode(map));
    return parts;
}

Transfer transferParts(NetworkMap &from, NetworkMap &to, const MapSelection &parts,
                       double grid, int fromBranch, int toBranch)
{
    // What is there, but for the way back: that stands where the view keeps it.
    MapSelection there;
    for (const MapNode &node : std::as_const(to.nodes)) {
        if (node.kind != NodeKind::Uplink)
            there.nodes.insert(node.id);
    }
    for (int i = 0; i < int(to.areas.size()); ++i)
        there.areas.insert(i);
    const QRectF taken = frameOf(to, there);
    const int uplink = uplinkNode(to);
    const bool onlyWayBack = hasOnlyWayBack(to);

    const QHash<int, int> parents = nodeParents(from);
    MapSelection moved;
    QHash<int, int> numbers; // in 'to', by those in 'from'
    int top = NO_NODE;
    for (const MapNode &node : std::as_const(from.nodes)) {
        if (!parts.nodes.contains(node.id))
            continue;
        const int id = addNode(to, node);
        numbers.insert(node.id, id);
        moved.nodes.insert(id);
        if (top == NO_NODE && node.partOf == NO_NODE && !node.isShortcut()
            && !parts.nodes.contains(parents.value(node.id)))
            top = id;
    }
    for (MapNode &node : to.nodes) {
        if (moved.nodes.contains(node.id))
            node.partOf = numbers.value(node.partOf, NO_NODE);
    }
    for (const MapLink &link : std::as_const(from.links)) {
        if (!numbers.contains(link.from) || !numbers.contains(link.to))
            continue;
        MapLink copy = link;
        copy.from = numbers.value(link.from);
        copy.to = numbers.value(link.to);
        to.links.append(copy);
    }
    for (int i = 0; i < int(from.areas.size()); ++i) {
        if (!parts.areas.contains(i))
            continue;
        moved.areas.insert(int(to.areas.size()));
        to.areas.append(from.areas.at(i));
    }
    const QRectF frame = frameOf(to, moved);
    if (frame.intersects(taken)) {
        const double down = std::ceil((taken.bottom() - frame.top()) / grid + 1) * grid;
        moveParts(to, moved, QPointF(0, down));
    }
    // The links across what is moved.
    int cut = 0;
    for (const MapLink &link : std::as_const(from.links)) {
        const bool fromMoved = numbers.contains(link.from);
        if (fromMoved == numbers.contains(link.to))
            continue;
        const int child = parents.value(link.from) == link.to ? link.from : link.to;
        const int parent = child == link.from ? link.to : link.from;
        const auto nodeOf = [&](int id) -> MapNode & {
            return numbers.contains(id) ? to.nodes[nodeIndex(to, numbers.value(id))]
                                        : from.nodes[nodeIndex(from, id)];
        };
        MapNode &below = nodeOf(child);
        MapNode &above = nodeOf(parent);
        // Hung on the pill of the branch it goes to: on its way back there.
        if (numbers.contains(child) && toBranch != NO_BRANCH && above.branch == toBranch
            && uplink != NO_NODE && canLink(to, uplink, below.id)) {
            to.links.append(MapLink{uplink, below.id, link.label});
            continue;
        }
        // Hung on the way back, gone to the map of the pill: on the pill.
        if (numbers.contains(child) && above.kind == NodeKind::Uplink
            && fromBranch != NO_BRANCH) {
            const auto door = std::find_if(to.nodes.cbegin(), to.nodes.cend(),
                                           [fromBranch](const MapNode &node) {
                                               return node.branch == fromBranch;
                                           });
            if (door != to.nodes.cend() && canLink(to, door->id, below.id)) {
                to.links.append(MapLink{door->id, below.id, link.label});
                continue;
            }
        }
        if (canBeMarkEnd(below) && canBeMarkEnd(above) && below.markTo.isEmpty()) {
            below.markTo = ensureKey(above);
            below.markLabel = link.label;
        } else {
            ++cut;
        }
    }
    if (onlyWayBack && top != NO_NODE && to.nodes.at(nodeIndex(to, top)).markTo.isEmpty()
        && canLink(to, uplink, top))
        to.links.append(MapLink{uplink, top, QString()});
    // Moved, not deleted: the shortcuts left behind still find their nodes.
    for (MapNode &node : from.nodes) {
        if (parts.nodes.contains(node.id))
            node.key.clear();
    }
    removeParts(from, parts);
    return {numbers, cut};
}

namespace {

// What leaves the map with the area: its contents, but not the area itself.
MapSelection splitParts(const NetworkMap &map, int area)
{
    MapSelection selection;
    selection.areas.insert(area);
    MapSelection parts = movableParts(map, selection);
    parts.areas.remove(area);
    return parts;
}

} // namespace

bool canSplitArea(const NetworkMap &map, int area)
{
    if (area < 0 || area >= map.areas.size())
        return false;
    const MapSelection parts = splitParts(map, area);
    return !parts.nodes.contains(map.root)
           && std::any_of(map.nodes.cbegin(), map.nodes.cend(), [&parts](const MapNode &node) {
                  return parts.nodes.contains(node.id) && !node.isShortcut();
              });
}

AreaSplit splitArea(NetworkMap &from, NetworkMap &to, int area, int branch, const QString &name,
                    double grid)
{
    const MapArea taken = from.areas.at(area);
    const MapSelection parts = splitParts(from, area);
    // The links by which nodes of the area hang on nodes outside.
    const QHash<int, int> parents = nodeParents(from);
    QList<MapLink> entries;
    for (const MapLink &link : std::as_const(from.links)) {
        const bool fromInside = parts.nodes.contains(link.from);
        if (fromInside == parts.nodes.contains(link.to))
            continue;
        const int inner = fromInside ? link.from : link.to;
        if (parents.value(inner) == (fromInside ? link.to : link.from))
            entries.append(link);
    }

    const Transfer moved = transferParts(from, to, parts, grid);
    from.areas.removeOne(taken);

    MapNode pill;
    pill.name = name;
    pill.kind = NodeKind::Router;
    pill.branch = branch;
    const QPointF centre = taken.rect.center();
    pill.position = QPointF(std::round(centre.x() / grid), std::round(centre.y() / grid)) * grid;
    AreaSplit split;
    split.pill = addNode(from, pill);
    split.cutLinks = moved.cutLinks;
    if (entries.isEmpty())
        return split;

    // The pill hangs where the first of them did.
    MapLink first = entries.first();
    const bool fromInside = parts.nodes.contains(first.from);
    const int outer = fromInside ? first.to : first.from;
    (fromInside ? first.from : first.to) = split.pill;
    first.bends.clear();
    if (!canLink(from, outer, split.pill))
        return split;
    from.links.append(first);
    // In the place of the link transferParts() has made to the way back, and
    // of the marks of those that hung on the same node.
    const int uplink = uplinkNode(to);
    to.links.removeIf([uplink](const MapLink &link) {
        return link.from == uplink || link.to == uplink;
    });
    for (const MapLink &link : std::as_const(entries)) {
        const bool inside = parts.nodes.contains(link.from);
        if ((inside ? link.to : link.from) != outer)
            continue;
        MapNode &inner =
            to.nodes[nodeIndex(to, moved.numbers.value(inside ? link.from : link.to))];
        inner.markTo.clear();
        inner.markLabel.clear();
        if (canLink(to, uplink, inner.id))
            to.links.append(MapLink{uplink, inner.id, link.label});
    }
    return split;
}

} // namespace pingala
