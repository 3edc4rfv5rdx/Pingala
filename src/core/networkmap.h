#pragma once

#include <QCoreApplication>
#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QPointF>
#include <QRectF>
#include <QString>

namespace netmon {

// What a node is; it decides the drawing on the map.
enum class NodeKind { Router, WifiRouter, Switch, AccessPoint, Server, Tv, Internet, Other };

// Node numbers are positive; this one stands for "no node".
constexpr int NO_NODE = 0;

// Positions and sizes beyond this are a mistake in the file.
constexpr int MAX_COORDINATE = 100000;

// How large drawings and texts are on a map, in percent of their usual size.
constexpr int USUAL_ITEM_PERCENT = 100;
constexpr int MIN_ITEM_PERCENT = 50;
constexpr int MAX_ITEM_PERCENT = 400;

// Positions and sizes are in map units: one unit is one pixel of the screen
// when the map is shown at its natural size.
struct MapNode
{
    int id = NO_NODE;
    QString name;
    // IP address or host name; empty for a node that cannot be pinged.
    QString host;
    NodeKind kind = NodeKind::Other;
    // The centre of the drawing.
    QPointF position;
    QString note;
};

struct MapLink
{
    int from = NO_NODE;
    int to = NO_NODE;
    QString label;
};

// A titled frame around a group of nodes.
struct MapArea
{
    QString title;
    QRectF rect;
};

// The map: a forest of nodes. Links never close a ring.
struct NetworkMap
{
    // The node this computer is connected to; NO_NODE only in an empty map.
    int root = NO_NODE;
    int itemPercent = USUAL_ITEM_PERCENT;
    QList<MapNode> nodes;
    QList<MapLink> links;
    QList<MapArea> areas;

    double itemScale() const { return itemPercent / 100.0; }
};

inline bool operator==(const MapNode &a, const MapNode &b)
{
    return a.id == b.id && a.name == b.name && a.host == b.host && a.kind == b.kind
           && a.position == b.position && a.note == b.note;
}

inline bool operator==(const MapArea &a, const MapArea &b)
{
    return a.title == b.title && a.rect == b.rect;
}

// For every node, the next node on the way from it to the root. The root
// itself has NO_NODE. In a part of the map not linked to the root, the part's
// first node takes the root's place.
QHash<int, int> nodeParents(const NetworkMap &map);

// Reading and writing of a map file. On failure these return false and put a
// message for the user into 'error'; reading leaves 'map' as it was then.
class MapFile
{
    Q_DECLARE_TR_FUNCTIONS(netmon::MapFile)

public:
    static bool read(const QString &path, NetworkMap &map, QString &error);
    static bool fromJson(const QJsonObject &root, NetworkMap &map, QString &error);

    // Keeps the former file as a backup. A map that could not be read again
    // is not written.
    static bool write(const QString &path, const NetworkMap &map, QString &error);
    static QJsonObject toJson(const NetworkMap &map);
};

} // namespace netmon
