#include "networkmap.h"

#include "jsonio.h"

#include <QHostAddress>
#include <QRegularExpression>

#include <QSet>
#include <QStringList>

#include <algorithm>
#include <climits>
#include <utility>

namespace pingala {

namespace {

const char FILE_TYPE_MAP[] = "pingala-map";
// The newest format of the file this program reads.
const int MAP_FORMAT = 1;

const char KEY_ROOT[] = "root";
const char KEY_MAIN[] = "main";
const char KEY_ITEM_PERCENT[] = "itemPercent";
const char KEY_NODES[] = "nodes";
const char KEY_LINKS[] = "links";
const char KEY_AREAS[] = "areas";
const char KEY_ID[] = "id";
const char KEY_NAME[] = "name";
const char KEY_HOST[] = "host";
const char KEY_KIND[] = "kind";
const char KEY_NOTE[] = "note";
const char KEY_INTERVAL[] = "intervalMs";
const char KEY_DOWN_AFTER[] = "downAfter";
const char KEY_LOSS[] = "lossPercent";
const char KEY_SLOW[] = "slowMs";
const char KEY_HTTPS[] = "https";
const char KEY_WEB_PORT[] = "webPort";
const char KEY_MAINTENANCE[] = "maintenance";
const char KEY_NO_ALARM[] = "noAlarm";
const char KEY_ROUND_THE_CLOCK[] = "roundTheClock";
const char KEY_BRANCH[] = "branch";
const char KEY_PILL_PERCENT[] = "pillPercent";
const char KEY_PART_OF[] = "partOf";
const char KEY_KEY[] = "key";
const char KEY_SHORTCUT_OF[] = "shortcutOf";
const char KEY_MARK_TO[] = "markTo";
const char KEY_MARK_LABEL[] = "markLabel";
const char KEY_X[] = "x";
const char KEY_Y[] = "y";
const char KEY_WIDTH[] = "width";
const char KEY_HEIGHT[] = "height";
const char KEY_FROM[] = "from";
const char KEY_TO[] = "to";
const char KEY_LABEL[] = "label";
const char KEY_TITLE[] = "title";
const char KEY_LABEL_PLACE[] = "labelPlace";
const char KEY_BENDS[] = "bends";
const char KEY_TITLE_X[] = "titleX";
const char KEY_TITLE_Y[] = "titleY";

// Names of the kinds in the file, in the order of NodeKind.
const QStringList &kindNames()
{
    static const QStringList names = {
        QStringLiteral("router"),   QStringLiteral("wifi"),   QStringLiteral("switch"),
        QStringLiteral("ap"),       QStringLiteral("server"), QStringLiteral("tv"),
        QStringLiteral("internet"), QStringLiteral("other"),  QStringLiteral("uplink"),
        QStringLiteral("computer"), QStringLiteral("hypervisor"), QStringLiteral("vm"),
        QStringLiteral("backup"),   QStringLiteral("nas"),    QStringLiteral("ilo"),
        QStringLiteral("interface"),
    };
    return names;
}

// Text that may be absent is not written when empty.
void putOptional(QJsonObject &object, const char *key, const QString &text)
{
    if (!text.isEmpty())
        object.insert(QLatin1String(key), text);
}

// A number is not written when it is the usual one.
void putUnusual(QJsonObject &object, const char *key, int value, int usual)
{
    if (value != usual)
        object.insert(QLatin1String(key), value);
}

void putLimit(QJsonObject &object, const char *key, int limit)
{
    putUnusual(object, key, limit, COMMON_LIMIT);
}

void putPosition(QJsonObject &object, const QPointF &position)
{
    object.insert(QLatin1String(KEY_X), position.x());
    object.insert(QLatin1String(KEY_Y), position.y());
}

QPointF readPosition(JsonReader &reader, const QJsonObject &object, const QString &where)
{
    const double x = reader.number(object, KEY_X, where, -MAX_COORDINATE, MAX_COORDINATE);
    const double y = reader.number(object, KEY_Y, where, -MAX_COORDINATE, MAX_COORDINATE);
    return QPointF(x, y);
}

// The representative of the group 'id' is in: nodes linked so far share one.
int groupOf(const QHash<int, int> &groups, int id)
{
    while (groups.value(id) != id)
        id = groups.value(id);
    return id;
}

} // namespace

QHash<int, int> nodeParents(const NetworkMap &map)
{
    QHash<int, QList<int>> neighbours;
    for (const MapLink &link : map.links) {
        neighbours[link.from].append(link.to);
        neighbours[link.to].append(link.from);
    }

    QList<int> starts;
    if (map.root != NO_NODE)
        starts.append(map.root);
    for (const MapNode &node : map.nodes) {
        if (!node.markTo.isEmpty())
            starts.append(node.id);
    }
    for (const MapNode &node : map.nodes)
        starts.append(node.id);

    QHash<int, int> parents;
    for (int start : starts) {
        if (parents.contains(start))
            continue;
        parents.insert(start, NO_NODE);
        QList<int> waiting = {start};
        while (!waiting.isEmpty()) {
            const int id = waiting.takeLast();
            const QList<int> next = neighbours.value(id);
            for (int neighbour : next) {
                if (parents.contains(neighbour))
                    continue;
                parents.insert(neighbour, id);
                waiting.append(neighbour);
            }
        }
    }
    return parents;
}

quint32 ipv4Of(const QString &host)
{
    const QHostAddress address(host.trimmed());
    return address.protocol() == QAbstractSocket::IPv4Protocol ? address.toIPv4Address() : 0;
}

bool isHost(const QString &host)
{
    static const QRegularExpression digitsAndDots(QStringLiteral("^[0-9.]+$"));
    if (digitsAndDots.match(host).hasMatch()) {
        const QStringList parts = host.split(QLatin1Char('.'));
        if (parts.size() != 4)
            return false;
        for (const QString &part : parts) {
            // "010" is 8 to some programs.
            if (part.isEmpty() || part.size() > 3 || part.toInt() > 255
                || (part.size() > 1 && part.startsWith(QLatin1Char('0'))))
                return false;
        }
        // Those from 224 on are of groups, or of nobody, as those of 0 are.
        const int first = parts.first().toInt();
        return first > 0 && first < 224;
    }
    static const QRegularExpression name(
        QStringLiteral("^(?=.{1,253}$)LABEL(\\.LABEL)*\\.?$")
            .replace(QLatin1String("LABEL"),
                     QLatin1String("[\\p{L}\\p{N}_]([\\p{L}\\p{N}_-]{0,61}[\\p{L}\\p{N}_])?")),
        QRegularExpression::UseUnicodePropertiesOption);
    return name.match(host).hasMatch();
}

QString hostKey(const QString &host)
{
    const quint32 address = ipv4Of(host);
    return address != 0 ? QHostAddress(address).toString() : host.trimmed().toLower();
}

namespace {

const MapNode *nodeById(const NetworkMap &map, int id)
{
    for (const MapNode &node : map.nodes) {
        if (node.id == id)
            return &node;
    }
    return nullptr;
}

bool areLinked(const NetworkMap &map, int a, int b)
{
    for (const MapLink &link : map.links) {
        if ((link.from == a && link.to == b) || (link.from == b && link.to == a))
            return true;
    }
    return false;
}

} // namespace

double drawingBottom(NodeKind kind)
{
    switch (kind) {
    case NodeKind::Router:
        return 32;
    case NodeKind::Uplink:
        return 14; // UPLINK_RADIUS
    case NodeKind::WifiRouter:
        return 20;
    case NodeKind::Switch:
        return 17;
    case NodeKind::AccessPoint:
    case NodeKind::Tv:
        return 19;
    case NodeKind::Server:
    case NodeKind::Hypervisor:
    case NodeKind::Backup:
        return 29;
    case NodeKind::Internet:
    case NodeKind::Other:
        return 18;
    case NodeKind::Computer:
        return 16;
    case NodeKind::VirtualMachine:
        return 22;
    case NodeKind::Nas:
        return 24;
    case NodeKind::Ilo:
    case NodeKind::Interface:
        break;
    }
    return PART_HALF_HEIGHT;
}

QPointF partPlace(const NetworkMap &map, const MapNode &whole, int index)
{
    const double shift = drawingBottom(whole.kind) + (2 * index + 1) * PART_HALF_HEIGHT;
    return whole.position + QPointF(0, shift * map.itemScale());
}

int partIndex(const NetworkMap &map, const MapNode &part)
{
    if (part.partOf == NO_NODE)
        return -1;
    int index = 0;
    for (const MapNode &node : map.nodes) {
        if (node.id == part.id)
            return index;
        if (node.partOf == part.partOf)
            ++index;
    }
    return -1;
}

void placeParts(NetworkMap &map)
{
    QHash<int, int> placed; // parts of each whole so far
    for (int i = 0; i < int(map.nodes.size()); ++i) {
        const MapNode *whole = nodeById(map, map.nodes.at(i).partOf);
        if (!whole)
            continue;
        const QPointF place = partPlace(map, *whole, placed[whole->id]++);
        map.nodes[i].position =
            QPointF(place.x(), std::min(place.y(), double(MAX_COORDINATE)));
    }
}

QLineF linkLine(const NetworkMap &map, const MapLink &link)
{
    const MapNode *from = nodeById(map, link.from);
    const MapNode *to = nodeById(map, link.to);
    if (!from || !to)
        return QLineF();
    // The link of a part to where its whole is linked: beside that of the
    // whole, on the side of the part.
    const auto beside = [&map](const MapNode &part, const MapNode &other) {
        const MapNode *whole = nodeById(map, part.partOf);
        if (!whole || !areLinked(map, whole->id, other.id))
            return QLineF();
        const QLineF line(other.position, whole->position);
        const double length = line.length();
        if (length <= 0)
            return QLineF();
        QPointF across(-line.dy() / length, line.dx() / length);
        if (QPointF::dotProduct(across, part.position - whole->position) < 0)
            across = -across;
        const int lines = partIndex(map, part) + 1;
        return line.translated(across * (lines * PAIR_GAP * map.itemScale()));
    };
    QLineF line = beside(*to, *from);
    if (!line.isNull())
        return line;
    line = beside(*from, *to);
    if (!line.isNull())
        return QLineF(line.p2(), line.p1());
    return QLineF(from->position, to->position);
}

QList<QPointF> linkPath(const NetworkMap &map, const MapLink &link)
{
    const MapNode *from = nodeById(map, link.from);
    const MapNode *to = nodeById(map, link.to);
    if (!from || !to)
        return {};
    if (link.bends.isEmpty()) {
        const QLineF line = linkLine(map, link);
        return {line.p1(), line.p2()};
    }
    QList<QPointF> path = link.bends;
    path.prepend(from->position);
    path.append(to->position);
    return path;
}

QList<QList<int>> sameHostNodes(const NetworkMap &map)
{
    QStringList order;
    QHash<QString, QList<int>> byHost;
    for (const MapNode &node : map.nodes) {
        if (node.host.isEmpty())
            continue;
        const QString key = hostKey(node.host);
        if (!byHost.contains(key))
            order.append(key);
        byHost[key].append(node.id);
    }
    QList<QList<int>> groups;
    for (const QString &key : std::as_const(order)) {
        if (byHost.value(key).size() > 1)
            groups.append(byHost.value(key));
    }
    return groups;
}

NetworkMap restingMap(const NetworkMap &map)
{
    const QHash<int, int> parents = nodeParents(map);
    QSet<int> asked;
    for (const MapNode &node : map.nodes) {
        if (!node.roundTheClock)
            continue;
        for (int id = node.id; id != NO_NODE && !asked.contains(id); id = parents.value(id))
            asked.insert(id);
    }
    NetworkMap resting = map;
    for (MapNode &node : resting.nodes) {
        if (!asked.contains(node.id))
            node.host.clear();
    }
    return resting;
}

QUrl webUrl(const MapNode &node)
{
    QUrl url;
    url.setScheme(node.https ? QStringLiteral("https") : QStringLiteral("http"));
    url.setHost(node.host);
    if (node.webPort != USUAL_PORT)
        url.setPort(node.webPort);
    return url;
}

void dropUselessMarks(MapNode &node)
{
    if (canBeMarked(node))
        return;
    node.maintenance = false;
    node.noAlarm = false;
    node.roundTheClock = false;
}

bool MapFile::read(const QString &path, NetworkMap &map, QString &error)
{
    QJsonObject root;
    if (!JsonFile::read(path, root, error))
        return false;
    if (!fromJson(root, map, error)) {
        error = withPlace(path, error);
        return false;
    }
    return true;
}

bool MapFile::write(const QString &path, const NetworkMap &map, QString &error)
{
    const QJsonObject root = toJson(map);
    NetworkMap readAgain;
    if (!fromJson(root, readAgain, error)) {
        error = withPlace(path, error);
        return false;
    }
    return JsonFile::write(path, root, error);
}

bool MapFile::holds(const QString &path, const NetworkMap &map)
{
    // As it is once written and read again.
    const auto settled = [](NetworkMap each) {
        for (MapNode &node : each.nodes) {
            if (node.kind == NodeKind::Uplink)
                node.position = QPointF();
        }
        QString ignored;
        fromJson(toJson(each), each, ignored);
        return toJson(each);
    };
    NetworkMap held;
    QString ignored;
    return read(path, held, ignored) && settled(held) == settled(map);
}

QJsonObject MapFile::toJson(const NetworkMap &map)
{
    QJsonArray nodes;
    for (const MapNode &node : map.nodes) {
        QJsonObject object;
        object.insert(QLatin1String(KEY_ID), node.id);
        object.insert(QLatin1String(KEY_NAME), node.name);
        putOptional(object, KEY_HOST, node.host);
        object.insert(QLatin1String(KEY_KIND), kindNames().at(int(node.kind)));
        putPosition(object, node.position);
        putOptional(object, KEY_NOTE, node.note);
        putLimit(object, KEY_INTERVAL, node.limits.intervalMs);
        putLimit(object, KEY_DOWN_AFTER, node.limits.downAfter);
        putLimit(object, KEY_LOSS, node.limits.lossPercent);
        putLimit(object, KEY_SLOW, node.limits.slowMs);
        if (node.https)
            object.insert(QLatin1String(KEY_HTTPS), true);
        putUnusual(object, KEY_WEB_PORT, node.webPort, USUAL_PORT);
        if (node.maintenance)
            object.insert(QLatin1String(KEY_MAINTENANCE), true);
        if (node.noAlarm)
            object.insert(QLatin1String(KEY_NO_ALARM), true);
        if (node.roundTheClock)
            object.insert(QLatin1String(KEY_ROUND_THE_CLOCK), true);
        putUnusual(object, KEY_BRANCH, node.branch, NO_BRANCH);
        putUnusual(object, KEY_PILL_PERCENT, node.pillPercent, USUAL_ITEM_PERCENT);
        putUnusual(object, KEY_PART_OF, node.partOf, NO_NODE);
        putOptional(object, KEY_KEY, node.key);
        putOptional(object, KEY_SHORTCUT_OF, node.shortcutOf);
        putOptional(object, KEY_MARK_TO, node.markTo);
        putOptional(object, KEY_MARK_LABEL, node.markLabel);
        nodes.append(object);
    }
    QJsonArray links;
    for (const MapLink &link : map.links) {
        QJsonObject object;
        object.insert(QLatin1String(KEY_FROM), link.from);
        object.insert(QLatin1String(KEY_TO), link.to);
        putOptional(object, KEY_LABEL, link.label);
        putUnusual(object, KEY_LABEL_PLACE, link.labelPlace, MapLink().labelPlace);
        QJsonArray bends;
        for (const QPointF &bend : link.bends) {
            QJsonObject point;
            putPosition(point, bend);
            bends.append(point);
        }
        if (!bends.isEmpty())
            object.insert(QLatin1String(KEY_BENDS), bends);
        links.append(object);
    }
    QJsonArray areas;
    for (const MapArea &area : map.areas) {
        QJsonObject object;
        putOptional(object, KEY_TITLE, area.title);
        putPosition(object, area.rect.topLeft());
        object.insert(QLatin1String(KEY_WIDTH), area.rect.width());
        object.insert(QLatin1String(KEY_HEIGHT), area.rect.height());
        putUnusual(object, KEY_TITLE_X, area.titleX, MapArea().titleX);
        putUnusual(object, KEY_TITLE_Y, area.titleY, MapArea().titleY);
        areas.append(object);
    }

    QJsonObject root = JsonFile::withHeader(FILE_TYPE_MAP, MAP_FORMAT);
    if (map.root != NO_NODE)
        root.insert(QLatin1String(KEY_ROOT), map.root);
    if (map.isMain)
        root.insert(QLatin1String(KEY_MAIN), true);
    putUnusual(root, KEY_ITEM_PERCENT, map.itemPercent, USUAL_ITEM_PERCENT);
    root.insert(QLatin1String(KEY_NODES), nodes);
    root.insert(QLatin1String(KEY_LINKS), links);
    root.insert(QLatin1String(KEY_AREAS), areas);
    return root;
}

bool MapFile::fromJson(const QJsonObject &root, NetworkMap &map, QString &error)
{
    JsonReader reader;
    NetworkMap result;
    reader.header(root, FILE_TYPE_MAP, MAP_FORMAT);

    // Each node starts as a group of its own; a link joins two groups.
    QHash<int, int> groups;
    // Reads a reference to a node that must exist.
    const auto readNodeId = [&](const QJsonObject &object, const char *key,
                                const QString &where) {
        const int id = reader.integer(object, key, where, 1, INT_MAX);
        if (reader.ok() && !groups.contains(id))
            reader.fail(JsonReader::pathOf(where, key), tr("no such node"));
        return id;
    };

    const auto readLimit = [&](const QJsonObject &object, const char *key, const QString &where,
                               const Range &range) {
        return reader.optionalInteger(object, key, where, range.least, range.most, COMMON_LIMIT);
    };

    const QList<QJsonObject> nodes = reader.objectList(root, KEY_NODES, QString());
    for (int i = 0; i < int(nodes.size()); ++i) {
        const QJsonObject &object = nodes.at(i);
        const QString where = JsonReader::pathOf(QLatin1String(KEY_NODES), i);
        MapNode node;
        node.id = reader.integer(object, KEY_ID, where, 1, INT_MAX);
        if (reader.ok() && groups.contains(node.id))
            reader.fail(JsonReader::pathOf(where, KEY_ID), tr("duplicate number"));
        node.name = reader.nonEmptyString(object, KEY_NAME, where);
        node.host = reader.optionalString(object, KEY_HOST, where).trimmed();
        node.kind = static_cast<NodeKind>(reader.choice(object, KEY_KIND, where, kindNames()));
        node.position = readPosition(reader, object, where);
        node.note = reader.optionalString(object, KEY_NOTE, where);
        node.limits.intervalMs = readLimit(object, KEY_INTERVAL, where, INTERVAL_MS_RANGE);
        node.limits.downAfter = readLimit(object, KEY_DOWN_AFTER, where, DOWN_AFTER_RANGE);
        node.limits.lossPercent = readLimit(object, KEY_LOSS, where, LOSS_PERCENT_RANGE);
        node.limits.slowMs = readLimit(object, KEY_SLOW, where, SLOW_MS_RANGE);
        node.https = reader.optionalFlag(object, KEY_HTTPS, where);
        node.webPort = reader.optionalInteger(object, KEY_WEB_PORT, where, PORT_RANGE.least,
                                              PORT_RANGE.most, USUAL_PORT);
        node.maintenance = reader.optionalFlag(object, KEY_MAINTENANCE, where);
        node.noAlarm = reader.optionalFlag(object, KEY_NO_ALARM, where);
        node.roundTheClock = reader.optionalFlag(object, KEY_ROUND_THE_CLOCK, where);
        dropUselessMarks(node);
        node.branch = reader.optionalInteger(object, KEY_BRANCH, where, 1, INT_MAX, NO_BRANCH);
        node.pillPercent =
            reader.optionalInteger(object, KEY_PILL_PERCENT, where, MIN_ITEM_PERCENT,
                                   MAX_ITEM_PERCENT, USUAL_ITEM_PERCENT);
        node.partOf = reader.optionalInteger(object, KEY_PART_OF, where, 1, INT_MAX, NO_NODE);
        node.key = reader.optionalString(object, KEY_KEY, where);
        node.shortcutOf = reader.optionalString(object, KEY_SHORTCUT_OF, where);
        if (node.isShortcut()) {
            node.host.clear();
            node.branch = NO_BRANCH;
            dropUselessMarks(node);
        }
        if (canBeMarkEnd(node)) {
            node.markTo = reader.optionalString(object, KEY_MARK_TO, where);
            node.markLabel = reader.optionalString(object, KEY_MARK_LABEL, where);
        }
        groups.insert(node.id, node.id);
        result.nodes.append(node);
    }
    // Parts, once all the nodes they may name are known.
    QHash<int, int> partOf; // by the numbers of the nodes
    QSet<int> shortcuts;
    for (const MapNode &node : std::as_const(result.nodes)) {
        partOf.insert(node.id, node.partOf);
        if (node.isShortcut())
            shortcuts.insert(node.id);
    }
    for (int i = 0; reader.ok() && i < int(result.nodes.size()); ++i) {
        const int whole = result.nodes.at(i).partOf;
        if (whole == NO_NODE)
            continue;
        const QString where =
            JsonReader::pathOf(JsonReader::pathOf(QLatin1String(KEY_NODES), i), KEY_PART_OF);
        if (!partOf.contains(whole))
            reader.fail(where, tr("no such node"));
        else if (whole == result.nodes.at(i).id || partOf.value(whole) != NO_NODE)
            reader.fail(where, tr("a part of a part"));
        else if (shortcuts.contains(whole) || shortcuts.contains(result.nodes.at(i).id))
            reader.fail(where, tr("a shortcut has no links or parts"));
    }

    const QList<QJsonObject> links = reader.optionalObjectList(root, KEY_LINKS, QString());
    for (int i = 0; i < int(links.size()); ++i) {
        const QJsonObject &object = links.at(i);
        const QString where = JsonReader::pathOf(QLatin1String(KEY_LINKS), i);
        MapLink link;
        link.from = readNodeId(object, KEY_FROM, where);
        link.to = readNodeId(object, KEY_TO, where);
        link.label = reader.optionalString(object, KEY_LABEL, where);
        link.labelPlace =
            reader.optionalInteger(object, KEY_LABEL_PLACE, where, PLACE_RANGE.least,
                                   PLACE_RANGE.most, link.labelPlace);
        const QList<QJsonObject> bends = reader.optionalObjectList(object, KEY_BENDS, where);
        for (int k = 0; k < int(bends.size()); ++k) {
            link.bends.append(readPosition(
                reader, bends.at(k),
                JsonReader::pathOf(JsonReader::pathOf(where, KEY_BENDS), k)));
        }
        if (reader.ok() && (shortcuts.contains(link.from) || shortcuts.contains(link.to)))
            reader.fail(where, tr("a shortcut has no links or parts"));
        if (reader.ok()) {
            const int fromGroup = groupOf(groups, link.from);
            const int toGroup = groupOf(groups, link.to);
            // Also a node linked to itself, and a second link of one pair.
            if (fromGroup == toGroup)
                reader.fail(where, tr("closes a ring"));
            groups.insert(fromGroup, toGroup);
        }
        result.links.append(link);
    }

    const QList<QJsonObject> areas = reader.optionalObjectList(root, KEY_AREAS, QString());
    for (int i = 0; i < int(areas.size()); ++i) {
        const QJsonObject &object = areas.at(i);
        const QString where = JsonReader::pathOf(QLatin1String(KEY_AREAS), i);
        MapArea area;
        area.title = reader.optionalString(object, KEY_TITLE, where);
        const QPointF corner = readPosition(reader, object, where);
        const double width = reader.number(object, KEY_WIDTH, where, 1, MAX_COORDINATE);
        const double height = reader.number(object, KEY_HEIGHT, where, 1, MAX_COORDINATE);
        area.rect = QRectF(corner, QSizeF(width, height));
        area.titleX = reader.optionalInteger(object, KEY_TITLE_X, where, PLACE_BEFORE,
                                             PLACE_AFTER, area.titleX);
        area.titleY = reader.optionalInteger(object, KEY_TITLE_Y, where, PLACE_BEFORE,
                                             PLACE_AFTER, area.titleY);
        result.areas.append(area);
    }

    result.isMain = reader.optionalFlag(root, KEY_MAIN, QString());
    result.itemPercent = reader.optionalInteger(root, KEY_ITEM_PERCENT, QString(),
                                                MIN_ITEM_PERCENT, MAX_ITEM_PERCENT,
                                                USUAL_ITEM_PERCENT);
    if (!result.nodes.isEmpty())
        result.root = readNodeId(root, KEY_ROOT, QString());

    if (!reader.ok()) {
        error = reader.error();
        return false;
    }
    placeParts(result);
    map = result;
    return true;
}

} // namespace pingala
