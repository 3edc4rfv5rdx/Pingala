#include "mapset.h"

#include "jsonio.h"
#include "mapedit.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>
#include <utility>

namespace pingala {

const char MAP_FILE_FILTER[] = "*.json";
const char MAP_FILE_SUFFIX[] = ".json";

namespace {

// The number of a new branch has at least this many digits, the first ones
// zeros: "07.Filial7".
const int BRANCH_DIGITS = 2;
// "23.Filial8": the number, the point, the name.
const char BRANCH_NAME_PATTERN[] = R"(^(\d+)\.(.+)$)";

// Paths are compared in one form.
QString absolute(const QString &path)
{
    return QFileInfo(path).absoluteFilePath();
}

} // namespace

QStringList mapFilesIn(const QString &folder)
{
    const QDir dir(folder);
    QStringList paths;
    const QStringList names = dir.entryList({QLatin1String(MAP_FILE_FILTER)}, QDir::Files,
                                            QDir::Name | QDir::IgnoreCase);
    for (const QString &name : names)
        paths.append(dir.absoluteFilePath(name));
    return paths;
}

MapFileName parseMapFileName(const QString &path)
{
    MapFileName result;
    result.name = QFileInfo(path).completeBaseName();
    static const QRegularExpression pattern{QLatin1String(BRANCH_NAME_PATTERN)};
    const QRegularExpressionMatch match = pattern.match(result.name);
    if (!match.hasMatch())
        return result;
    // The number is never a part of the name: "00.Main" is Main too, but it
    // is no branch.
    result.name = match.captured(2);
    bool ok = false;
    const int number = match.captured(1).toInt(&ok);
    if (ok && number > NO_BRANCH)
        result.branch = number;
    return result;
}

QString branchFileName(int branch, const QString &name)
{
    return QStringLiteral("%1").arg(branch, BRANCH_DIGITS, 10, QLatin1Char('0')) + QLatin1Char('.')
           + name + QLatin1String(MAP_FILE_SUFFIX);
}

QString renamedMapFileName(const QString &path, const MapRename &rename)
{
    if (rename.branch != NO_BRANCH)
        return branchFileName(rename.newBranch, rename.to);
    // A number that makes no branch, "00.", is kept.
    static const QRegularExpression pattern{QLatin1String(BRANCH_NAME_PATTERN)};
    const QRegularExpressionMatch match = pattern.match(QFileInfo(path).completeBaseName());
    const QString number = match.hasMatch() ? match.captured(1) + QLatin1Char('.') : QString();
    return number + rename.to + QLatin1String(MAP_FILE_SUFFIX);
}

bool renameDoors(NetworkMap &map, const MapRename &rename, bool isBranchOfIt)
{
    bool changed = false;
    for (MapNode &node : map.nodes) {
        const bool toBranch = rename.branch != NO_BRANCH && node.branch == rename.branch;
        if (toBranch && node.branch != rename.newBranch) {
            node.branch = rename.newBranch;
            changed = true;
        }
        const bool leads = toBranch || (isBranchOfIt && node.kind == NodeKind::Uplink);
        if (leads && node.name == rename.from && node.name != rename.to) {
            node.name = rename.to;
            changed = true;
        }
    }
    return changed;
}

bool renameMapFile(const QString &from, const QString &to, const MapRename &rename,
                   const QList<SetMap> &set, const BackUpFile &backUp, QString &error)
{
    struct Change
    {
        QString path;
        NetworkMap before;
        NetworkMap after;
    };
    const QString renamed = absolute(from);
    QStringList watched;
    QStringList itsBranches; // their ways back bear its name
    for (const SetMap &map : set) {
        watched.append(map.path);
        if (map.parent >= 0 && set.at(map.parent).path == renamed)
            itsBranches.append(map.path);
    }
    QList<Change> changes;
    const QStringList paths = mapFilesIn(QFileInfo(from).absolutePath());
    for (const QString &path : paths) {
        if (path == renamed)
            continue;
        Change change;
        change.path = path;
        QString unreadable;
        if (!MapFile::read(path, change.before, unreadable)) {
            if (!watched.contains(path))
                continue; // it leads nowhere
            error = unreadable;
            return false;
        }
        change.after = change.before;
        if (!renameDoors(change.after, rename, itsBranches.contains(path)))
            continue;
        if (!backUp(path, error))
            return false;
        changes.append(change);
    }
    if (from != to && !QFile::rename(from, to)) {
        error = MapSet::cannotRename(from);
        return false;
    }
    for (int i = 0; i < int(changes.size()); ++i) {
        if (MapFile::write(changes.at(i).path, changes.at(i).after, error))
            continue;
        // Back to what it was; what fails here too is told with the rest.
        QStringList errors{error};
        for (int k = 0; k < i; ++k) {
            QString again;
            if (!MapFile::write(changes.at(k).path, changes.at(k).before, again))
                errors.append(again);
        }
        if (from != to && !QFile::rename(to, from))
            errors.append(MapSet::cannotRename(to));
        error = errors.join(QLatin1Char('\n'));
        return false;
    }
    return true;
}

int nextBranchNumber(const QString &folder, int own)
{
    QSet<int> taken;
    const QStringList paths = mapFilesIn(folder);
    for (const QString &path : paths) {
        taken.insert(parseMapFileName(path).branch);
        // A node may still lead to a branch whose file is gone.
        NetworkMap map;
        QString error;
        if (!MapFile::read(path, map, error))
            continue;
        for (const MapNode &node : std::as_const(map.nodes))
            taken.insert(node.branch);
    }
    taken.remove(own);
    int number = NO_BRANCH + 1;
    while (taken.contains(number))
        ++number;
    return number;
}

QString MapSet::cannotRename(const QString &path)
{
    return withPlace(path, tr("cannot be renamed"));
}

bool MapSet::load(const QString &path, QString &error, const QString &top)
{
    return build(path, nullptr, top.isEmpty() ? QString() : absolute(top), error);
}

void MapSet::load(const QString &path, const NetworkMap &map)
{
    QString error;
    build(path, &map, indexOf(path) < 0 ? QString() : m_maps.first().path, error);
}

NetworkMap MapSet::withShortcuts(const NetworkMap &map) const
{
    NetworkMap shown = map;
    for (MapNode &node : shown.nodes) {
        if (!node.isShortcut())
            continue;
        const MapNode *original = shortcutTarget(node.shortcutOf);
        if (!original)
            continue;
        MapNode drawn = *original;
        drawn.id = node.id;
        drawn.position = node.position;
        drawn.partOf = NO_NODE;
        drawn.pillPercent = node.pillPercent;
        drawn.branch = NO_BRANCH;
        drawn.key.clear();
        drawn.shortcutOf = node.shortcutOf;
        node = drawn;
    }
    return shown;
}

const MapNode *MapSet::shortcutTarget(const QString &key) const
{
    const auto place = placeOfKey(key);
    if (place.first < 0)
        return nullptr;
    const NetworkMap &map = m_maps.at(place.first).map;
    return &map.nodes.at(nodeIndex(map, place.second));
}

std::pair<int, int> MapSet::placeOfKey(const QString &key) const
{
    for (int index = 0; index < int(m_maps.size()); ++index) {
        for (const MapNode &node : m_maps.at(index).map.nodes) {
            if (node.key == key)
                return {index, node.id};
        }
    }
    return {-1, NO_NODE};
}

QList<NodeMark> MapSet::marks(int index, int node) const
{
    QList<NodeMark> marks;
    if (index < 0 || index >= int(m_maps.size()))
        return marks;
    const QList<MapNode> &nodes = m_maps.at(index).map.nodes;
    const auto own = std::find_if(nodes.cbegin(), nodes.cend(),
                                  [node](const MapNode &each) { return each.id == node; });
    if (own == nodes.cend())
        return marks;
    NodeMark above;
    above.name = QStringLiteral("?");
    above.label = own->markLabel;
    above.isOwn = true;
    QList<NodeMark> below;
    for (int i = 0; i < int(m_maps.size()); ++i) {
        for (const MapNode &other : m_maps.at(i).map.nodes) {
            if (!own->markTo.isEmpty() && above.map < 0 && other.key == own->markTo) {
                above.map = i;
                above.node = other.id;
                above.name = other.name;
            }
            if (!own->key.isEmpty() && other.markTo == own->key)
                below.append({i, other.id, other.name, other.markLabel, false});
        }
    }
    if (!own->markTo.isEmpty())
        marks.append(above);
    return marks + below;
}

int MapSet::indexOf(const QString &path) const
{
    const QString wanted = absolute(path);
    for (int i = 0; i < int(m_maps.size()); ++i) {
        if (m_maps.at(i).path == wanted)
            return i;
    }
    return -1;
}

int MapSet::joinedId(int index, int node) const
{
    if (index < 0 || index >= int(m_maps.size()))
        return NO_NODE;
    return m_maps.at(index).ids.value(node, NO_NODE);
}

int MapSet::branchAt(int index, int node) const
{
    for (int i = 0; i < int(m_maps.size()); ++i) {
        if (m_maps.at(i).parent == index && m_maps.at(i).door == node)
            return i;
    }
    return -1;
}

QList<int> MapSet::behind(int index, int node) const
{
    QList<int> ids;
    const int first = branchAt(index, node);
    if (first < 0)
        return ids;
    // Children come after their parents in the list.
    QSet<int> under = {first};
    for (int i = first; i < int(m_maps.size()); ++i) {
        const SetMap &branch = m_maps.at(i);
        if (!under.contains(i)) {
            if (!under.contains(branch.parent))
                continue;
            under.insert(i);
        }
        const int uplink = uplinkNode(branch.map);
        for (const MapNode &each : branch.map.nodes) {
            if (each.id != uplink && !each.isShortcut() && !each.isSilent())
                ids.append(branch.ids.value(each.id));
        }
    }
    return ids;
}

bool MapSet::build(const QString &asGiven, const NetworkMap *given, const QString &wantedTop,
                   QString &error)
{
    const QString path = absolute(asGiven);
    QStringList paths = mapFilesIn(QFileInfo(path).absolutePath());
    if (!paths.contains(path))
        paths.prepend(path);

    QHash<QString, Read> read;
    QHash<int, QStringList> branches;
    for (const QString &each : paths) {
        Read &file = read[each];
        if (given && each == path) {
            file.ok = true;
            file.map = *given;
        } else {
            file.ok = MapFile::read(each, file.map, file.error);
        }
        const int branch = parseMapFileName(each).branch;
        if (branch != NO_BRANCH)
            branches[branch].append(each);
    }
    // An edit of one map must not end the watching of another whose file has
    // been broken or removed meanwhile.
    if (given && !wantedTop.isEmpty()) {
        for (const SetMap &known : std::as_const(m_maps)) {
            Read &file = read[known.path];
            if (file.ok)
                continue;
            if (!paths.contains(known.path)) {
                MapFile::read(known.path, file.map, file.error); // tells why
                // Given another name, the file is read under that one.
                const int branch = known.fileName.branch;
                if (branch != NO_BRANCH && !branches.contains(branch))
                    branches[branch].append(known.path);
            }
            file.ok = true;
            file.map = known.map;
        }
    }

    m_maps.clear();
    m_problems.clear();
    if (!read.value(path).ok) {
        error = read.value(path).error;
        join();
        return false;
    }

    const auto leadsHere = [&](const QString &from) {
        QStringList ignored;
        const QList<SetMap> tree = treeOf(from, read, branches, ignored);
        return std::any_of(tree.cbegin(), tree.cend(),
                           [&path](const SetMap &map) { return map.path == path; });
    };
    // The one wanted, or the first main map that leads to this one.
    QString top = path;
    if (read.value(wantedTop).ok && leadsHere(wantedTop)) {
        top = wantedTop;
    } else {
        for (const QString &each : std::as_const(paths)) {
            const Read &file = read.value(each);
            if (file.ok && file.map.isMain && leadsHere(each)) {
                top = each;
                break;
            }
        }
    }
    m_maps = treeOf(top, read, branches, m_problems);
    join();
    return true;
}

QList<SetMap> MapSet::treeOf(const QString &top, const QHash<QString, Read> &read,
                             const QHash<int, QStringList> &branches,
                             QStringList &problems) const
{
    QList<SetMap> tree;
    SetMap first;
    first.path = top;
    first.fileName = parseMapFileName(top);
    first.map = read.value(top).map;
    tree.append(first);
    if (!read.value(top).error.isEmpty())
        problems.append(read.value(top).error);
    QSet<QString> taken = {top};
    for (int i = 0; i < int(tree.size()); ++i) {
        // Copied: the list grows.
        const QList<MapNode> nodes = tree.at(i).map.nodes;
        for (const MapNode &node : nodes) {
            if (node.branch == NO_BRANCH)
                continue;
            const QString number = QString::number(node.branch);
            const QStringList files = branches.value(node.branch);
            if (files.isEmpty()) {
                problems.append(withPlace(number, tr("no such map")));
                continue;
            }
            if (files.size() > 1)
                problems.append(withPlace(number, tr("several maps")));
            const QString &path = files.first();
            if (taken.contains(path)) {
                problems.append(withPlace(number, tr("led to twice")));
                continue;
            }
            const Read &file = read.value(path);
            if (!file.error.isEmpty())
                problems.append(file.error);
            if (!file.ok)
                continue;
            taken.insert(path);
            SetMap branch;
            branch.path = path;
            branch.fileName = parseMapFileName(path);
            branch.map = file.map;
            branch.parent = i;
            branch.door = node.id;
            tree.append(branch);
        }
    }
    return tree;
}

int MapSet::registered(const QString &path, int node)
{
    QHash<int, int> &ids = m_registry[path];
    auto it = ids.find(node);
    if (it == ids.end())
        it = ids.insert(node, ++m_lastId);
    return it.value();
}

void MapSet::join()
{
    m_joined = NetworkMap();
    m_mapOf.clear();
    for (int i = 0; i < int(m_maps.size()); ++i) {
        SetMap &set = m_maps[i];
        const NetworkMap &map = set.map;
        set.ids.clear();
        // Parents come first, so the door has its number already.
        const int door = i > 0 ? m_maps.at(set.parent).ids.value(set.door) : NO_NODE;
        const int uplink = i > 0 ? uplinkNode(map) : NO_NODE;
        const int first = int(m_joined.nodes.size());
        for (const MapNode &node : map.nodes) {
            if (node.id == uplink) {
                set.ids.insert(node.id, door);
                continue;
            }
            if (node.isShortcut())
                continue; // told its node below
            MapNode joined = node;
            joined.id = registered(set.path, node.id);
            if (i > 0)
                joined.name = withPlace(set.fileName.name, node.name);
            set.ids.insert(node.id, joined.id);
            m_mapOf.insert(joined.id, i);
            m_joined.nodes.append(joined);
        }
        // Numbered now, the nodes of this map can be told their wholes.
        for (int k = first; k < int(m_joined.nodes.size()); ++k) {
            int &partOf = m_joined.nodes[k].partOf;
            if (partOf != NO_NODE)
                partOf = set.ids.value(partOf, NO_NODE);
        }
        for (const MapLink &link : map.links) {
            MapLink joined = link;
            joined.from = set.ids.value(link.from);
            joined.to = set.ids.value(link.to);
            m_joined.links.append(joined);
        }
        const bool rootMarked =
            std::any_of(map.nodes.cbegin(), map.nodes.cend(), [&map](const MapNode &node) {
                return node.id == map.root && !node.markTo.isEmpty();
            });
        if (i > 0 && uplink == NO_NODE && set.ids.contains(map.root) && !rootMarked) {
            MapLink hanging;
            hanging.from = door;
            hanging.to = set.ids.value(map.root);
            m_joined.links.append(hanging);
        }
    }
    if (!m_maps.isEmpty())
        m_joined.root = m_maps.first().ids.value(m_maps.first().map.root, NO_NODE);
    // A shortcut goes by the number of its node, on whatever map that is.
    QHash<QString, int> keys;
    for (const SetMap &set : std::as_const(m_maps)) {
        for (const MapNode &node : set.map.nodes) {
            if (!node.key.isEmpty() && !keys.contains(node.key))
                keys.insert(node.key, set.ids.value(node.id));
        }
    }
    // A link by marks is a link like the others.
    for (const SetMap &set : std::as_const(m_maps)) {
        for (const MapNode &node : set.map.nodes) {
            const int above = keys.value(node.markTo, NO_NODE);
            const int id = set.ids.value(node.id, NO_NODE);
            if (!node.markTo.isEmpty() && above != NO_NODE && id != NO_NODE && above != id)
                m_joined.links.append(MapLink{above, id, node.markLabel});
        }
    }
    for (SetMap &set : m_maps) {
        for (const MapNode &node : std::as_const(set.map.nodes)) {
            if (node.isShortcut())
                set.ids.insert(node.id, keys.value(node.shortcutOf, NO_NODE));
        }
    }
}

} // namespace pingala
