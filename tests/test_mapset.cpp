#include "mapedit.h"
#include "mapset.h"
#include "networkmap.h"
#include "nodestate.h"

#include <QDir>
#include <QTemporaryDir>
#include <QtTest>

using namespace pingala;

namespace {

MapNode node(NodeKind kind, const QString &name, const QString &host,
             int branch = NO_BRANCH)
{
    MapNode result;
    result.kind = kind;
    result.name = name;
    result.host = host;
    result.branch = branch;
    return result;
}

// Core - Pill, the pill leading to the branch 'branch'.
NetworkMap mainMap(int branch)
{
    NetworkMap map;
    map.isMain = true;
    addNode(map, node(NodeKind::Router, QStringLiteral("Core"), QStringLiteral("10.0.0.1")));
    addNode(map, node(NodeKind::Router, QStringLiteral("Pill"), QStringLiteral("10.0.1.1"),
                      branch));
    map.links = {MapLink{1, 2, QString()}};
    return map;
}

// The way back, and a switch behind it; with no way back the switch alone.
NetworkMap branchMap(bool withUplink)
{
    NetworkMap map;
    if (withUplink)
        addNode(map, node(NodeKind::Uplink, QStringLiteral("Back"), QString()));
    addNode(map, node(NodeKind::Switch, QStringLiteral("SW"), QStringLiteral("10.0.1.2")));
    if (withUplink)
        map.links = {MapLink{1, 2, QString()}};
    return map;
}

void write(const QTemporaryDir &folder, const QString &name, const NetworkMap &map)
{
    QString error;
    QVERIFY2(MapFile::write(folder.filePath(name), map, error), qPrintable(error));
}

int nodeNamed(const NetworkMap &map, const QString &name)
{
    for (const MapNode &each : map.nodes) {
        if (each.name == name)
            return each.id;
    }
    return NO_NODE;
}

} // namespace

class TestMapSet : public QObject
{
    Q_OBJECT

private slots:
    void joinsShortcutsWithTheirNodes()
    {
        QTemporaryDir folder;
        NetworkMap main = mainMap(1);
        NetworkMap branch = branchMap(true);
        QVERIFY(addShortcut(main, 1, QPointF(0, 100)) != NO_NODE);
        const int far = addNode(branch, node(NodeKind::Other, QStringLiteral("Far"), QString()));
        branch.nodes[nodeIndex(branch, far)].shortcutOf = main.nodes.first().key;
        write(folder, QStringLiteral("00.Main.json"), main);
        write(folder, QStringLiteral("01.Office.json"), branch);

        MapSet set;
        QString error;
        QVERIFY2(set.load(folder.filePath(QStringLiteral("00.Main.json")), error),
                 qPrintable(error));
        // Core, Pill and SW: the shortcuts are no nodes of their own.
        QCOMPARE(set.joined().nodes.size(), 3);
        QCOMPARE(set.joinedId(0, 3), set.joinedId(0, 1));
        QCOMPARE(set.joinedId(1, far), set.joinedId(0, 1));
        const NetworkMap shown = set.withShortcuts(set.maps().at(1).map);
        QCOMPARE(shown.nodes.at(nodeIndex(shown, far)).host, QStringLiteral("10.0.0.1"));
        QVERIFY(!set.behind(0, 2).contains(set.joinedId(0, 1)));
    }

    void renamesMaps()
    {
        MapRename rename;
        rename.from = QStringLiteral("Office");
        rename.to = QStringLiteral("Shop");
        rename.branch = 7;
        rename.newBranch = 3;
        QCOMPARE(renamedMapFileName(QStringLiteral("/m/07.Office.json"), rename),
                 QStringLiteral("03.Shop.json"));
        MapRename top;
        top.from = QStringLiteral("Main");
        top.to = QStringLiteral("Root");
        QCOMPARE(renamedMapFileName(QStringLiteral("00.Main.json"), top),
                 QStringLiteral("00.Root.json"));
        QCOMPARE(renamedMapFileName(QStringLiteral("Main.json"), top),
                 QStringLiteral("Root.json"));

        NetworkMap map;
        MapNode node;
        node.name = QStringLiteral("Office");
        node.branch = 7;
        addNode(map, node); // leads to it
        node.name = QStringLiteral("Shop door"); // named by the user
        addNode(map, node);
        node.name = QStringLiteral("Office");
        node.branch = 8; // leads elsewhere
        addNode(map, node);
        node.branch = NO_BRANCH;
        node.kind = NodeKind::Uplink; // the way back from a branch of it
        addNode(map, node);
        NetworkMap above = map;
        QVERIFY(renameDoors(above, rename, false));
        QCOMPARE(above.nodes.at(0).name, QStringLiteral("Shop"));
        QCOMPARE(above.nodes.at(0).branch, 3);
        QCOMPARE(above.nodes.at(1).name, QStringLiteral("Shop door"));
        QCOMPARE(above.nodes.at(1).branch, 3); // it leads there all the same
        QCOMPARE(above.nodes.at(2).name, QStringLiteral("Office"));
        QCOMPARE(above.nodes.at(2).branch, 8);
        QCOMPARE(above.nodes.at(3).name, QStringLiteral("Office"));
        QVERIFY(!renameDoors(above, rename, false)); // done already

        MapRename office = rename;
        office.branch = NO_BRANCH; // the map renamed is no branch
        NetworkMap below = map;
        QVERIFY(renameDoors(below, office, true));
        QCOMPARE(below.nodes.at(0).name, QStringLiteral("Office"));
        QCOMPARE(below.nodes.at(0).branch, 7);
        QCOMPARE(below.nodes.at(3).name, QStringLiteral("Shop"));
    }

    void renamesFilesTogether()
    {
        QTemporaryDir folder;
        write(folder, QStringLiteral("A.json"), mainMap(5));
        write(folder, QStringLiteral("B.json"), mainMap(5)); // leads there too
        write(folder, QStringLiteral("05.Pill.json"), branchMap(true));
        const QString from = folder.filePath(QStringLiteral("05.Pill.json"));
        const QString to = folder.filePath(QStringLiteral("01.Shop.json"));
        MapSet set;
        QString error;
        QVERIFY2(set.load(folder.filePath(QStringLiteral("A.json")), error), qPrintable(error));
        MapRename rename;
        rename.from = QStringLiteral("Pill");
        rename.to = QStringLiteral("Shop");
        rename.branch = 5;
        rename.newBranch = 1;
        const auto doorOf = [&folder](const char *name) {
            NetworkMap map;
            QString ignored;
            MapFile::read(folder.filePath(QLatin1String(name)), map, ignored);
            return map.nodes.value(1);
        };

        // The second of them has no backup: nothing is done.
        const auto failsAtB = [](const QString &path, QString &reason) {
            reason = QStringLiteral("full");
            return !path.endsWith(QStringLiteral("B.json"));
        };
        QVERIFY(!renameMapFile(from, to, rename, set.maps(), failsAtB, error));
        QCOMPARE(error, QStringLiteral("full"));
        QVERIFY(QFile::exists(from) && !QFile::exists(to));
        QCOMPARE(doorOf("A.json").branch, 5);

        // It goes away before it is written: the first one is put back.
        const auto spoilsB = [](const QString &path, QString &) {
            if (path.endsWith(QStringLiteral("B.json"))) {
                QFile::remove(path);
                QDir().mkpath(path + QStringLiteral("/in the way"));
            }
            return true;
        };
        QVERIFY(!renameMapFile(from, to, rename, set.maps(), spoilsB, error));
        QVERIFY(error.contains(QStringLiteral("B.json")));
        QVERIFY(QFile::exists(from) && !QFile::exists(to));
        QCOMPARE(doorOf("A.json").branch, 5);
        QCOMPARE(doorOf("A.json").name, QStringLiteral("Pill"));
        QVERIFY(QDir(folder.filePath(QStringLiteral("B.json"))).removeRecursively());

        write(folder, QStringLiteral("B.json"), mainMap(5));
        const auto works = [](const QString &, QString &) { return true; };
        QVERIFY2(renameMapFile(from, to, rename, set.maps(), works, error), qPrintable(error));
        QVERIFY(!QFile::exists(from) && QFile::exists(to));
        for (const char *name : {"A.json", "B.json"}) {
            QCOMPARE(doorOf(name).branch, 1);
            QCOMPARE(doorOf(name).name, QStringLiteral("Shop"));
        }
    }

    void readsFileNames()
    {
        MapFileName name = parseMapFileName(QStringLiteral("/m/23.Filial8.json"));
        QCOMPARE(name.branch, 23);
        QCOMPARE(name.name, QStringLiteral("Filial8"));
        name = parseMapFileName(QStringLiteral("Main.json"));
        QCOMPARE(name.branch, NO_BRANCH);
        QCOMPARE(name.name, QStringLiteral("Main"));
        name = parseMapFileName(QStringLiteral("00.root.json"));
        QCOMPARE(name.branch, NO_BRANCH);
        QCOMPARE(name.name, QStringLiteral("root"));
        name = parseMapFileName(QStringLiteral("1.2.3.json"));
        QCOMPARE(name.branch, 1);
        QCOMPARE(name.name, QStringLiteral("2.3"));
        name = parseMapFileName(QStringLiteral("07.Seven.json"));
        QCOMPARE(name.branch, 7);
        QCOMPARE(name.name, QStringLiteral("Seven"));
        QCOMPARE(branchFileName(7, QStringLiteral("A")), QStringLiteral("07.A.json"));
        QCOMPARE(branchFileName(123, QStringLiteral("A")), QStringLiteral("123.A.json"));
    }

    void numbersNewBranch()
    {
        QTemporaryDir folder;
        QCOMPARE(nextBranchNumber(folder.path()), 1);
        write(folder, QStringLiteral("Main.json"), NetworkMap());
        write(folder, QStringLiteral("4.A.json"), NetworkMap());
        write(folder, QStringLiteral("12.B.json"), NetworkMap());
        QCOMPARE(nextBranchNumber(folder.path()), 1); // the first one not taken
        write(folder, QStringLiteral("1.C.json"), NetworkMap());
        write(folder, QStringLiteral("02.D.json"), NetworkMap());
        write(folder, QStringLiteral("3.E.json"), NetworkMap());
        QCOMPARE(nextBranchNumber(folder.path()), 5);
        // Led to still, its file gone.
        write(folder, QStringLiteral("Main.json"), mainMap(5));
        QCOMPARE(nextBranchNumber(folder.path()), 6);
        // A branch renumbered may take a free one below its own, or keep it.
        QCOMPARE(nextBranchNumber(folder.path(), 12), 6);
        QCOMPARE(nextBranchNumber(folder.path(), 4), 4);
    }

    void joinsBranch()
    {
        QTemporaryDir folder;
        write(folder, QStringLiteral("Main.json"), mainMap(5));
        write(folder, QStringLiteral("5.Branch.json"), branchMap(true));
        MapSet set;
        QString error;
        // Opened at the branch, the main map is at the top all the same.
        QVERIFY2(set.load(folder.filePath(QStringLiteral("5.Branch.json")), error),
                 qPrintable(error));
        QCOMPARE(set.maps().size(), 2);
        QCOMPARE(set.indexOf(folder.filePath(QStringLiteral("Main.json"))), 0);
        QCOMPARE(set.indexOf(folder.filePath(QStringLiteral("5.Branch.json"))), 1);
        QCOMPARE(set.maps().at(1).fileName.name, QStringLiteral("Branch"));
        QVERIFY(set.problems().isEmpty());

        const NetworkMap &joined = set.joined();
        QCOMPARE(joined.nodes.size(), 3); // the way back is the pill
        const int pill = set.joinedId(0, 2);
        QCOMPARE(set.joinedId(1, 1), pill);
        const int sw = nodeNamed(joined, QStringLiteral("Branch: SW"));
        QCOMPARE(set.joinedId(1, 2), sw);
        QCOMPARE(joined.root, set.joinedId(0, 1));
        QCOMPARE(nodeParents(joined).value(sw), pill);
        QCOMPARE(set.mapOf(pill), 0);
        QCOMPARE(set.mapOf(sw), 1);
        QCOMPARE(set.branchAt(0, 2), 1);
        QCOMPARE(set.branchAt(0, 1), -1);
        QCOMPARE(set.behind(0, 2), QList<int>{sw});
        QVERIFY(set.behind(0, 1).isEmpty());
    }

    void hangsBranchWithoutWayBack()
    {
        QTemporaryDir folder;
        write(folder, QStringLiteral("Main.json"), mainMap(5));
        write(folder, QStringLiteral("5.Branch.json"), branchMap(false));
        MapSet set;
        QString error;
        QVERIFY(set.load(folder.filePath(QStringLiteral("Main.json")), error));
        QCOMPARE(set.joined().nodes.size(), 3);
        QCOMPARE(nodeParents(set.joined()).value(set.joinedId(1, 1)), set.joinedId(0, 2));
    }

    void keepsNumbersThroughEdits()
    {
        QTemporaryDir folder;
        write(folder, QStringLiteral("Main.json"), mainMap(5));
        write(folder, QStringLiteral("5.Branch.json"), branchMap(true));
        const QString path = folder.filePath(QStringLiteral("Main.json"));
        MapSet set;
        QString error;
        QVERIFY(set.load(path, error));
        const int sw = set.joinedId(1, 2);
        NetworkMap edited = mainMap(5);
        addNode(edited, node(NodeKind::Server, QStringLiteral("New"), QStringLiteral("10.0.0.9")));
        set.load(path, edited);
        QCOMPARE(set.joined().nodes.size(), 4);
        QCOMPARE(set.joinedId(1, 2), sw);
        QVERIFY(set.joinedId(0, 3) != sw);
    }

    void gathersBehindNestedBranches()
    {
        QTemporaryDir folder;
        write(folder, QStringLiteral("Main.json"), mainMap(5));
        NetworkMap branch = branchMap(true);
        branch.nodes[1].maintenance = true;
        addNode(branch, node(NodeKind::Router, QStringLiteral("Deeper"), QStringLiteral("10.0.2.1"),
                             6));
        write(folder, QStringLiteral("5.Branch.json"), branch);
        write(folder, QStringLiteral("6.Deep.json"), branchMap(true));
        MapSet set;
        QString error;
        QVERIFY(set.load(folder.filePath(QStringLiteral("Main.json")), error));
        QCOMPARE(set.maps().size(), 3);
        QCOMPARE(set.maps().at(2).parent, 1);
        // Not the switch under maintenance.
        const QList<int> behind = set.behind(0, 2);
        QCOMPARE(behind.size(), 2);
        QVERIFY(behind.contains(set.joinedId(1, 3)));
        QVERIFY(behind.contains(set.joinedId(2, 2)));
    }

    void tellsProblems()
    {
        QTemporaryDir folder;
        NetworkMap main = mainMap(5);
        addNode(main, node(NodeKind::Router, QStringLiteral("Lost"), QStringLiteral("10.0.3.1"), 9));
        addNode(main, node(NodeKind::Router, QStringLiteral("Twice"), QStringLiteral("10.0.4.1"), 5));
        write(folder, QStringLiteral("Main.json"), main);
        write(folder, QStringLiteral("5.Branch.json"), branchMap(true));
        MapSet set;
        QString error;
        QVERIFY(set.load(folder.filePath(QStringLiteral("Main.json")), error));
        QCOMPARE(set.maps().size(), 2);
        QCOMPARE(set.problems().size(), 2);
        QVERIFY(set.problems().at(0).startsWith(QStringLiteral("9")));
        QVERIFY(set.problems().at(1).startsWith(QStringLiteral("5")));
    }

    void standsAloneWithoutMain()
    {
        QTemporaryDir folder;
        NetworkMap other = mainMap(5);
        other.isMain = false;
        write(folder, QStringLiteral("Other.json"), other);
        write(folder, QStringLiteral("5.Branch.json"), branchMap(true));
        MapSet set;
        QString error;
        // No main map leads to it: it is at the top, its way back a node of its own.
        QVERIFY(set.load(folder.filePath(QStringLiteral("5.Branch.json")), error));
        QCOMPARE(set.maps().size(), 1);
        QCOMPARE(set.joined().nodes.size(), 2);
        QVERIFY(set.joinedId(0, 1) != NO_NODE);
    }

    void keepsTopThroughEdits()
    {
        QTemporaryDir folder;
        NetworkMap top = mainMap(5);
        write(folder, QStringLiteral("A.json"), top); // a main map, first by name
        write(folder, QStringLiteral("B.json"), top);
        top.isMain = false;
        write(folder, QStringLiteral("C.json"), top);
        write(folder, QStringLiteral("05.Branch.json"), branchMap(true));
        const QString branchPath = folder.filePath(QStringLiteral("05.Branch.json"));
        NetworkMap edited = branchMap(true);
        edited.nodes[1].maintenance = true;
        // The second of two main maps, and one that is no main map.
        for (const QString &name : {QStringLiteral("B.json"), QStringLiteral("C.json")}) {
            const QString topPath = folder.filePath(name);
            MapSet set;
            QString error;
            QVERIFY2(set.load(topPath, error), qPrintable(error));
            const int core = set.joinedId(0, 1);
            set.load(branchPath, edited);
            QCOMPARE(set.maps().size(), 2);
            QCOMPARE(set.maps().first().path, topPath);
            QCOMPARE(set.indexOf(branchPath), 1);
            QCOMPARE(set.joinedId(0, 1), core);
            // As after a rename.
            QVERIFY2(set.load(branchPath, error, topPath), qPrintable(error));
            QCOMPARE(set.maps().first().path, topPath);
        }
    }

    void keepsMapsUnreadableSince()
    {
        QTemporaryDir folder;
        write(folder, QStringLiteral("Main.json"), mainMap(5));
        write(folder, QStringLiteral("05.Branch.json"), branchMap(true));
        const QString mainPath = folder.filePath(QStringLiteral("Main.json"));
        const QString branchPath = folder.filePath(QStringLiteral("05.Branch.json"));
        MapSet set;
        QString error;
        QVERIFY2(set.load(mainPath, error), qPrintable(error));
        QFile file(mainPath);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("{");
        file.close();
        set.load(branchPath, branchMap(true)); // broken
        QCOMPARE(set.maps().size(), 2);
        QCOMPARE(set.joined().nodes.size(), 3);
        QCOMPARE(set.problems().size(), 1);
        QVERIFY(QFile::remove(mainPath));
        set.load(branchPath, branchMap(true)); // gone
        QCOMPARE(set.maps().size(), 2);
        QCOMPARE(set.problems().size(), 1);
        write(folder, QStringLiteral("Main.json"), mainMap(5));
        set.load(branchPath, branchMap(true)); // back again
        QCOMPARE(set.maps().size(), 2);
        QVERIFY(set.problems().isEmpty());
        QVERIFY(QFile::remove(branchPath));
        set.load(mainPath, mainMap(5));
        QCOMPARE(set.maps().size(), 2);
        QCOMPARE(set.problems().size(), 1);
        // No longer led to, it is not missed.
        set.load(mainPath, mainMap(NO_BRANCH));
        QCOMPARE(set.maps().size(), 1);
        QVERIFY(set.problems().isEmpty());
    }

    void failsOnUnreadableMap()
    {
        QTemporaryDir folder;
        MapSet set;
        QString error;
        QVERIFY(!set.load(folder.filePath(QStringLiteral("None.json")), error));
        QVERIFY(!error.isEmpty());
        QVERIFY(set.maps().isEmpty());
        QVERIFY(set.joined().nodes.isEmpty());
    }

    void gathersState()
    {
        using S = NodeState;
        QVERIFY(gatheredState(S::Up, {S::Up, S::Unreachable}) == S::Up);
        // The link: its own, or with no address up when anything answers.
        QVERIFY(linkState(S::Up, {S::Down}) == S::Up);
        QVERIFY(linkState(S::NotChecked, {S::Down, S::Degraded}) == S::Up);
        QVERIFY(linkState(S::NotChecked, {S::Down}) == S::NotChecked);
        QVERIFY(linkState(S::LikelyDown, {S::Up}) == S::LikelyDown);
        QVERIFY(gatheredState(S::Up, {S::Degraded, S::Up}) == S::Degraded);
        QVERIFY(gatheredState(S::Up, {S::Degraded, S::LikelyDown}) == S::Down);
        QVERIFY(gatheredState(S::Degraded, {S::Down}) == S::Down);
        // Down itself: what is behind is only unreachable.
        QVERIFY(gatheredState(S::Down, {S::Up}) == S::Down);
        QVERIFY(gatheredState(S::Unknown, {S::Down}) == S::Unknown);
        // With no address.
        QVERIFY(gatheredState(S::NotChecked, {}) == S::NotChecked);
        QVERIFY(gatheredState(S::NotChecked, {S::Up, S::NotChecked}) == S::Up);
        QVERIFY(gatheredState(S::NotChecked, {S::Up, S::Degraded}) == S::Degraded);
        QVERIFY(gatheredState(S::NotChecked, {S::Up, S::Down}) == S::Down);
        QVERIFY(gatheredState(S::LikelyDown, {S::Unreachable}) == S::LikelyDown);
    }
};

QTEST_GUILESS_MAIN(TestMapSet)
#include "test_mapset.moc"
