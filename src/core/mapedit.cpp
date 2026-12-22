#include "mapedit.h"

#include <QHash>
#include <QRegularExpression>

#include <algorithm>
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

// A map has one way back.
bool isCopied(const MapNode &node, const MapSelection &parts)
{
    return parts.nodes.contains(node.id) && node.kind != NodeKind::Uplink;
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
        || node.kind == NodeKind::Ilo || node.kind == NodeKind::Interface)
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
    if (kind == NodeKind::Uplink)
        return uplinkNode(map) == NO_NODE && !hasParts(map, id);
    if (kind == NodeKind::Ilo || kind == NodeKind::Interface)
        return node.branch == NO_BRANCH;
    return true;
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
    if (map.nodes.isEmpty())
        map.root = node.id;
    map.nodes.append(node);
    return node.id;
}

bool canLink(const NetworkMap &map, int from, int to)
{
    if (nodeIndex(map, from) < 0 || nodeIndex(map, to) < 0)
        return false;
    const QHash<int, int> parents = nodeParents(map);
    return topOf(parents, from) != topOf(parents, to);
}

void removeParts(NetworkMap &map, const MapSelection &parts)
{
    QList<MapNode> nodes;
    for (const MapNode &node : std::as_const(map.nodes)) {
        if (!parts.nodes.contains(node.id))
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
    // A part whose whole is gone stays as a node of its own.
    for (MapNode &node : nodes) {
        if (parts.nodes.contains(node.partOf))
            node.partOf = NO_NODE;
    }
    map.nodes = nodes;
    map.links = links;
    map.areas = areas;
    if (nodeIndex(map, map.root) < 0)
        map.root = map.nodes.isEmpty() ? NO_NODE : map.nodes.first().id;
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

} // namespace pingala
