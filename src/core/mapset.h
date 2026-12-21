#pragma once

#include "networkmap.h"

#include <QCoreApplication>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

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
// The file name of the map of 'path' with another name; a number it has is
// kept: "07.Office.json" renamed Shop is "07.Shop.json".
QString renamedMapFileName(const QString &path, const QString &name);
// When a map is renamed from 'from' to 'to', the nodes of another map that
// lead to it and still bear the old name take the new one: those leading to
// its branch number, when it has one, and, when 'isBranchOfIt', the ways back
// of that map. False when none did.
bool renameDoors(NetworkMap &map, int branch, bool isBranchOfIt, const QString &from,
                 const QString &to);
// The number a new branch in the folder gets: one past the largest there,
// in the names of the files or in the nodes leading to branches.
int nextBranchNumber(const QString &folder);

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
    // Reads the map of 'path' and those watched with it, out of its folder:
    // when a main map there leads to it, that one is at the top, otherwise the
    // map itself is. False when the map of 'path' cannot be read, with the
    // reason in 'error'; the set is empty then.
    bool load(const QString &path, QString &error);
    // The same with 'map' in the place of what the file of 'path' holds.
    void load(const QString &path, const NetworkMap &map);

    const QList<SetMap> &maps() const { return m_maps; }
    // -1 when it is not in the set.
    int indexOf(const QString &path) const;
    const NetworkMap &joined() const { return m_joined; }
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
    // of the nodes not under maintenance, uplinks left out.
    QList<int> behind(int index, int node) const;

private:
    struct Read
    {
        bool ok = false;
        NetworkMap map;
        QString error;
    };

    bool build(const QString &asGiven, const NetworkMap *given, QString &error);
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
