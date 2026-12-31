#pragma once

#include <QCoreApplication>
#include <QHash>
#include <QJsonObject>
#include <QLineF>
#include <QList>
#include <QPointF>
#include <QRectF>
#include <QString>
#include <QUrl>

namespace pingala {

// What a node is; it decides the drawing on the map.
// Uplink: the way back to the map that leads to this one, drawn as a circle
// with "<<"; it has no address of its own.
// New kinds go to the end: the file names them by their place here.
enum class NodeKind {
    Router, WifiRouter, Switch, AccessPoint, Server, Tv, Internet, Other, Uplink, Computer,
    Hypervisor, VirtualMachine, Backup, Nas, Ilo, Interface
};

// Node numbers are positive; this one stands for "no node".
constexpr int NO_NODE = 0;
// Branch numbers, those at the start of the names of their files, are
// positive too; this one stands for "no branch".
constexpr int NO_BRANCH = 0;

// Positions and sizes beyond this are a mistake in the file.
constexpr int MAX_COORDINATE = 100000;

// How large drawings and texts are on a map, in percent of their usual size.
constexpr int USUAL_ITEM_PERCENT = 100;
constexpr int MIN_ITEM_PERCENT = 50;
constexpr int MAX_ITEM_PERCENT = 400;

// What a number may be, both ends included.
struct Range
{
    int least;
    int most;
    bool contains(int value) const { return value >= least && value <= most; }
};
constexpr Range INTERVAL_MS_RANGE{200, 600000};
// One miss alone is never a failure.
constexpr Range DOWN_AFTER_RANGE{2, 100};
constexpr Range LOSS_PERCENT_RANGE{0, 100};
constexpr Range SLOW_MS_RANGE{1, 600000};
constexpr Range PORT_RANGE{1, 65535};

// In the place of the port of a web page: the usual one of http or https.
constexpr int USUAL_PORT = 0;
constexpr int HTTP_PORT = 80;
constexpr int HTTPS_PORT = 443;

// In the place of a limit: the one common to all nodes holds.
constexpr int COMMON_LIMIT = -1;

// The limits a node has of its own; see MonitorConfig for what they mean.
struct NodeLimits
{
    int intervalMs = COMMON_LIMIT;
    int downAfter = COMMON_LIMIT;
    int lossPercent = COMMON_LIMIT;
    int slowMs = COMMON_LIMIT;
};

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
    NodeLimits limits;
    // How its web page is opened.
    bool https = false;
    int webPort = USUAL_PORT;
    // It is being worked on: asked as always, but its failure is no alarm.
    bool maintenance = false;
    // In work, but it may go away: asked as always, and its failure is no
    // alarm.
    bool noAlarm = false;
    // Asked out of work hours too, when the others rest.
    bool roundTheClock = false;
    // The number of the branch map this node leads to; such a node is drawn
    // as a pill. With no address it stands for the nodes of the branch the
    // way back is linked to.
    int branch = NO_BRANCH;
    // How large that pill is with the texts inside it, over the size of the
    // items of the whole map; as limited as that one.
    int pillPercent = USUAL_ITEM_PERCENT;
    // The node whose body this one is a part of, as an iLO of its server or
    // the outer interface of a router: the parts of a node stand under it
    // one under another, in the order of the map, at partPlace(), and have
    // no texts under them; NO_NODE for a node of its own. A part has no
    // parts.
    int partOf = NO_NODE;
    // A name of the node that stays when it is renamed or moved to another
    // map, given with its first shortcut; empty for the rest.
    QString key;
    // The key of the node, on any map of the set, that this one is a shortcut
    // of: a second drawing of it, with its state. It has no address, links or
    // parts of its own and is not watched; its name and kind are those the
    // node had, for when it is not found. Empty for a node of its own.
    QString shortcutOf;
    // The key of the node, on any map of the set, that this one is linked to
    // on the way to the root, when that link is no line but a pair of marks,
    // and the label of that link; empty for none.
    QString markTo;
    QString markLabel;

    bool isShortcut() const { return !shortcutOf.isEmpty(); }

    // Its failure is no alarm and is not counted.
    bool isSilent() const { return maintenance || noAlarm; }
};

// The address of the web page of a node that has an address.
QUrl webUrl(const MapNode &node);

// Maintenance, No alarm and Always act on the node watched. A way back is only a second
// drawing of its pill on the map above, and a shortcut of its node: they have
// no marks of their own.
inline bool canBeMarked(const MapNode &node)
{
    return node.kind != NodeKind::Uplink && !node.isShortcut();
}
// Takes the marks off a node that cannot have them.
void dropUselessMarks(MapNode &node);

// Where a text stands along a line, in percent of the way it can go.
constexpr Range PLACE_RANGE{0, 100};
constexpr int PLACE_MIDDLE = 50;
// In the same place for the title of an area: outside its frame.
constexpr int PLACE_BEFORE = -1;
constexpr int PLACE_AFTER = 101;

struct MapLink
{
    int from = NO_NODE;
    int to = NO_NODE;
    QString label;
    // Of the label, on the way from 'from' to 'to'.
    int labelPlace = PLACE_MIDDLE;
    // Where the line turns on its way from 'from' to 'to'.
    QList<QPointF> bends{};
};

// A titled frame around a group of nodes.
struct MapArea
{
    QString title;
    QRectF rect;
    // Of the title, from left to right and from top to bottom; at first above
    // the left corner.
    int titleX = 0;
    int titleY = PLACE_BEFORE;
};

// The map: a forest of nodes. Links never close a ring.
struct NetworkMap
{
    // The node this computer is connected to; NO_NODE only in an empty map.
    int root = NO_NODE;
    // The map at the top of its branches: they are watched with it.
    bool isMain = false;
    int itemPercent = USUAL_ITEM_PERCENT;
    QList<MapNode> nodes;
    QList<MapLink> links;
    QList<MapArea> areas;

    double itemScale() const { return itemPercent / 100.0; }
};

inline bool operator==(const NodeLimits &a, const NodeLimits &b)
{
    return a.intervalMs == b.intervalMs && a.downAfter == b.downAfter
           && a.lossPercent == b.lossPercent && a.slowMs == b.slowMs;
}

inline bool operator==(const MapNode &a, const MapNode &b)
{
    return a.id == b.id && a.name == b.name && a.host == b.host && a.kind == b.kind
           && a.position == b.position && a.note == b.note
           && a.limits == b.limits && a.https == b.https && a.webPort == b.webPort
           && a.maintenance == b.maintenance
           && a.noAlarm == b.noAlarm
           && a.roundTheClock == b.roundTheClock && a.branch == b.branch
           && a.pillPercent == b.pillPercent && a.partOf == b.partOf && a.key == b.key
           && a.shortcutOf == b.shortcutOf && a.markTo == b.markTo
           && a.markLabel == b.markLabel;
}

inline bool operator==(const MapArea &a, const MapArea &b)
{
    return a.title == b.title && a.rect == b.rect && a.titleX == b.titleX
           && a.titleY == b.titleY;
}

inline bool operator==(const MapLink &a, const MapLink &b)
{
    return a.from == b.from && a.to == b.to && a.label == b.label
           && a.labelPlace == b.labelPlace && a.bends == b.bends;
}

// Whether the node can be at an end of a link by marks: it is no way back and
// no shortcut.
inline bool canBeMarkEnd(const MapNode &node)
{
    return node.kind != NodeKind::Uplink && !node.isShortcut();
}

// For every node, the next node on the way from it to the root. The root
// itself has NO_NODE. In a part of the map not linked to the root, the node
// of it linked by a mark takes the root's place, or else its first node.
QHash<int, int> nodeParents(const NetworkMap &map);

// The IPv4 address the text stands for, read as it is pinged; 0 when it is
// a name or no IPv4 address.
quint32 ipv4Of(const QString &host);
// Whether a node can have this address: a whole IPv4 address of one computer,
// or a host name. What is all digits and dots is no name: "10.0.0" is an
// address not finished.
bool isHost(const QString &host);
// Addresses as they are compared: "Core.lan" is "core.lan", and an IPv4
// address is one however it is written.
QString hostKey(const QString &host);
// The nodes that share an address with another, in groups, in the order of
// the map.
QList<QList<int>> sameHostNodes(const NetworkMap &map);

// Half of the height of the board an iLO or an interface is drawn as; as a
// part it stands right under the drawing of its whole, and the texts of the
// whole go under it.
constexpr double PART_HALF_HEIGHT = 12.0;
// How far below its middle the drawing of a node of this kind ends, at the
// usual size; nodeicons.cpp draws them so, and a test holds the two together.
double drawingBottom(NodeKind kind);
// Between the two lines of "====", at the usual size.
constexpr double PAIR_GAP = 8.0;
// Where the part of 'whole' that is 'index'-th from the top stands.
QPointF partPlace(const NetworkMap &map, const MapNode &whole, int index);
// Which of the parts of its whole the node is, from the top; -1 when it is no
// part.
int partIndex(const NetworkMap &map, const MapNode &part);
// Puts every part where it stands, within the limits of the coordinates.
void placeParts(NetworkMap &map);
// Between the middles of the two nodes of the link. That of a part to the
// node its whole is linked to as well runs beside the link of the whole, to
// the whole, PAIR_GAP farther for each part above it: "====" to the one body.
QLineF linkLine(const NetworkMap &map, const MapLink &link);
// The points a link goes through: linkLine(), or, when it has bends, from the
// middle of its node through them to that of the other; empty when a node is
// not there.
QList<QPointF> linkPath(const NetworkMap &map, const MapLink &link);

// The map to watch while only the round-the-clock nodes are asked: the rest
// have no address in it, but for those on the way to a round-the-clock one,
// without which it could not be told what fell.
NetworkMap restingMap(const NetworkMap &map);

// Reading and writing of a map file. On failure these return false and put a
// message for the user into 'error'; reading leaves 'map' as it was then.
class MapFile
{
    Q_DECLARE_TR_FUNCTIONS(pingala::MapFile)

public:
    static bool read(const QString &path, NetworkMap &map, QString &error);
    static bool fromJson(const QJsonObject &root, NetworkMap &map, QString &error);

    // A map that could not be read again is not written.
    static bool write(const QString &path, const NetworkMap &map, QString &error);
    static QJsonObject toJson(const NetworkMap &map);

    // Whether the file holds this map, but for the place of the way back: that
    // follows the window. False when it cannot be read.
    static bool holds(const QString &path, const NetworkMap &map);
};

} // namespace pingala
