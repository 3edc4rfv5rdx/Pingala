#pragma once

#include "networkmap.h"

#include <QCoreApplication>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

#include <functional>
#include <utility>

namespace pingala {

// The files of maps: "<name>.json".
extern const char MAP_FILE_FILTER[];
extern const char MAP_FILE_SUFFIX[];

// The map files of the folder, by name, with their absolute paths.
QStringList mapFilesIn(const QString &folder);

// What the name of a map file says: "23.Filial8.json" is the branch 23 named
// Filial8; with no number, or with 0, the map is no branch: "00.Main.json" is
// named Main.
struct MapFileName
{
    int branch = NO_BRANCH;
    QString name;
};
MapFileName parseMapFileName(const QString &path);
// "23.Filial8.json", "07.Filial7.json"
QString branchFileName(int branch, const QString &name);
// A map given another name, and a branch another number with it.
struct MapRename
{
    QString from;
    QString to;
    // NO_BRANCH for a map that is no branch.
    int branch = NO_BRANCH;
    int newBranch = NO_BRANCH;
};
// The file name of the renamed map of 'path': "07.Office.json" renamed Shop
// as the branch 3 is "03.Shop.json"; "00.Main.json" renamed Root is
// "00.Root.json".
QString renamedMapFileName(const QString &path, const MapRename &rename);
// The nodes of another map that lead to the renamed one follow it: those
// leading to its branch take the new number, and, with those that are the
// ways back of a branch of it when 'isBranchOfIt', the new name when they
// still bear the old one. False when none has changed.
bool renameDoors(NetworkMap &map, const MapRename &rename, bool isBranchOfIt);
// The number a new branch in the folder gets: the first one not taken, in the
// names of the files or by the nodes leading to branches. The number 'own',
// that of a branch being renumbered, counts as not taken.
int nextBranchNumber(const QString &folder, int own = NO_BRANCH);

// One map of a set.
struct SetMap
{
    // Absolute.
    QString path;
    MapFileName fileName;
    NetworkMap map;
    // The map that leads to this one, and its node that does; -1 and NO_NODE
    // for the map at the top.
    int parent = -1;
    int door = NO_NODE;
    // The numbers of its nodes in the joined map, by their own.
    QHash<int, int> ids;
};

// Makes the backup of a file before it is changed; false with the reason in
// 'error'.
using BackUpFile = std::function<bool(const QString &path, QString &error)>;
// Renames the file 'from' to 'to', and has the nodes of the other maps of the
// folder follow it, as renameDoors() says. 'set' are the maps watched with it:
// none of them may be unreadable. All of it or nothing: false with the reason
// in 'error', the files being as they were.
bool renameMapFile(const QString &from, const QString &to, const MapRename &rename,
                   const QList<SetMap> &set, const BackUpFile &backUp, QString &error);
// One mark drawn at a node: the other end of a link that is no line.
struct NodeMark
{
    // Where that end is: its map in the set and its node there, -1 and
    // NO_NODE when it is not found.
    int map = -1;
    int node = NO_NODE;
    QString name;
    QString label;
    // The node the mark is at is the one linked to the other: it holds the
    // link, which can be removed there.
    bool isOwn = false;
};

// The maps watched together: one at the top, the branches its nodes lead to,
// and their branches in turn. They are joined into one map, the one that is
// pinged, in which a branch hangs on the node leading to it: the uplink of the
// branch is that node, or, when it has none, its root is linked to that node.
// So all that fails behind a node that is down is Unreachable.
//
// A node keeps its number in the joined map while its file keeps it, through
// every load() of this set.
class MapSet
{
    Q_DECLARE_TR_FUNCTIONS(pingala::MapSet)

public:
    // That the file could not be given another name.
    static QString cannotRename(const QString &path);

    // Reads the map of 'path' and those watched with it, out of its folder:
    // when a main map there leads to it, that one is at the top, otherwise the
    // map itself is. The map of 'top' is preferred to both while it leads
    // here. False when the map of 'path' cannot be read, with the reason in
    // 'error'; the set is empty then.
    bool load(const QString &path, QString &error, const QString &top = QString());
    // The same with 'map' in the place of what the file of 'path' holds. When
    // that is a map of this set, the set keeps its top, and those of its maps
    // that cannot be read any more stay as they were, told in problems().
    void load(const QString &path, const NetworkMap &map);

    const QList<SetMap> &maps() const { return m_maps; }
    // -1 when it is not in the set.
    int indexOf(const QString &path) const;
    const NetworkMap &joined() const { return m_joined; }
    // 'map' as it is drawn: each shortcut with all that its node is, in its own
    // place. Never to be saved.
    NetworkMap withShortcuts(const NetworkMap &map) const;
    // The node of the set with that key; null when none has it.
    const MapNode *shortcutTarget(const QString &key) const;
    // Where that node is: the index of its map and its number there; {-1,
    // NO_NODE} when none has the key.
    std::pair<int, int> placeOfKey(const QString &key) const;
    // The marks of the node 'node' of the map 'index': its own first, then
    // those of the nodes of the set linked to it.
    QList<NodeMark> marks(int index, int node) const;
    // What is wrong with the branches, for the user: those that are missing
    // or cannot be read.
    const QStringList &problems() const { return m_problems; }

    // The number of the node of the map 'index' in the joined map; NO_NODE
    // when there is none.
    int joinedId(int index, int node) const;
    // The map in which a node of the joined map is drawn, not counting the
    // uplinks; -1 when there is none.
    int mapOf(int joinedId) const { return m_mapOf.value(joinedId, -1); }
    // The map the node of the map 'index' leads to; -1 when none.
    int branchAt(int index, int node) const;
    // Of the branches behind that node, and theirs in turn: the joined numbers
    // of the nodes that are not silent, uplinks left out.
    QList<int> behind(int index, int node) const;

private:
    struct Read
    {
        // There is a map, though maybe not out of the file: 'error' tells.
        bool ok = false;
        NetworkMap map;
        QString error;
    };

    bool build(const QString &asGiven, const NetworkMap *given, const QString &wantedTop,
               QString &error);
    // The map at the top and all it leads to; what is wrong on the way goes to
    // 'problems'.
    QList<SetMap> treeOf(const QString &top, const QHash<QString, Read> &read,
                         const QHash<int, QStringList> &branches,
                         QStringList &problems) const;
    void join();
    int registered(const QString &path, int node);

    QList<SetMap> m_maps;
    NetworkMap m_joined;
    QStringList m_problems;
    QHash<int, int> m_mapOf;
    // Numbers in the joined map by file and the number in the file.
    QHash<QString, QHash<int, int>> m_registry;
    int m_lastId = NO_NODE;
};

} // namespace pingala
