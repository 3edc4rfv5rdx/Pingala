#include "jsonio.h"
#include "networkmap.h"
#include "nodestate.h"

#include <QTemporaryDir>
#include <QtTest>

#include <cmath>

using namespace pingala;

namespace {

// A map with nodes 1, 2 and 3, and whatever 'rest' adds.
QByteArray mapWith(const QByteArray &rest)
{
    return R"({"type": "pingala-map", "format": 1, "nodes": [
        {"id": 1, "name": "A", "host": "10.0.0.1", "kind": "router", "x": 0, "y": 0},
        {"id": 2, "name": "B", "kind": "switch", "x": 100, "y": 50.5},
        {"id": 3, "name": "C", "host": "c.lan", "kind": "ap", "x": -100, "y": 50}
        ], )" + rest + "}";
}

bool parseMap(const QByteArray &data, NetworkMap &map, QString &error)
{
    QJsonObject root;
    return JsonFile::parse(data, QString(), root, error) && MapFile::fromJson(root, map, error);
}

} // namespace

class TestNetworkMap : public QObject
{
    Q_OBJECT

private slots:
    void knowsHosts_data()
    {
        QTest::addColumn<QString>("host");
        QTest::addColumn<bool>("good");
        const QStringList good = {"10.0.0.1", "192.168.51.211", "223.255.255.255", "core",
                                  "Core.lan", "sw-51.211", "nas_2.office.lan.", "7.lan",
                                  "\u0441\u0435\u0440\u0432\u0435\u0440.lan"};
        const QStringList bad = {"", "10", "10.0.0", "10.0.0.", "10..0.1", "10.0.0.1.",
                                 "10.0.0.256", "10.0.0.1000", "10.0.0.01", "10.0.0.1.2",
                                 "0.0.0.0", "224.0.0.1", "255.255.255.255", "10,0,0,1",
                                 "10.0.0.1/24", "10.0.0.1:80", "10.0.0 .1", "http://core",
                                 "-core", "core-.lan", "core..lan", "fe80::1"};
        for (const QString &host : good)
            QTest::newRow(qPrintable(host)) << host << true;
        for (const QString &host : bad)
            QTest::newRow(host.isEmpty() ? "empty" : qPrintable(host)) << host << false;
    }

    void knowsHosts()
    {
        QFETCH(bool, good);
        QFETCH(QString, host);
        QCOMPARE(isHost(host), good);
    }

    void readsMap()
    {
        NetworkMap map;
        QString error;
        QVERIFY2(parseMap(mapWith(R"("root": 2, "links": [{"from": 2, "to": 1, "label": "1G"}],
                                     "areas": [{"title": "T", "x": 1, "y": 2,
                                                "width": 3, "height": 4}])"),
                          map, error),
                 qPrintable(error));
        QCOMPARE(map.root, 2);
        QCOMPARE(map.nodes.size(), 3);
        QCOMPARE(map.nodes.at(1).name, QStringLiteral("B"));
        QCOMPARE(map.nodes.at(1).position, QPointF(100, 50.5));
        QVERIFY(map.nodes.at(2).kind == NodeKind::AccessPoint);
        QCOMPARE(map.links.size(), 1);
        QCOMPARE(map.links.at(0).label, QStringLiteral("1G"));
        QCOMPARE(map.areas.at(0).rect, QRectF(1, 2, 3, 4));
        QVERIFY(initialState(map.nodes.at(0)) == NodeState::Unknown);
        QVERIFY(initialState(map.nodes.at(1)) == NodeState::NotChecked);
    }

    void readsEmptyMap()
    {
        NetworkMap map;
        QString error;
        QVERIFY2(parseMap(R"({"type": "pingala-map", "format": 1, "nodes": []})", map, error),
                 qPrintable(error));
        QCOMPARE(map.root, NO_NODE);
    }

    void rejectsWrongMaps_data()
    {
        QTest::addColumn<QByteArray>("data");
        QTest::addColumn<QString>("place");
        QTest::newRow("not json") << QByteArray("{\n\n!") << QString("line 3");
        QTest::newRow("another type")
            << QByteArray(R"({"type": "x", "format": 1, "nodes": []})") << QString();
        QTest::newRow("newer format")
            << QByteArray(R"({"type": "pingala-map", "format": 2, "nodes": []})") << QString();
        QTest::newRow("no root") << mapWith(R"("links": [])") << QString("root");
        QTest::newRow("unknown root") << mapWith(R"("root": 9)") << QString("root");
        QTest::newRow("link to nowhere")
            << mapWith(R"("root": 1, "links": [{"from": 1, "to": 9}])")
            << QString("links[0].to");
        QTest::newRow("link to itself")
            << mapWith(R"("root": 1, "links": [{"from": 1, "to": 1}])") << QString("links[0]");
        QTest::newRow("doubled link")
            << mapWith(R"("root": 1, "links": [{"from": 1, "to": 2}, {"from": 2, "to": 1}])")
            << QString("links[1]");
        QTest::newRow("ring")
            << mapWith(R"("root": 1, "links": [{"from": 1, "to": 2}, {"from": 2, "to": 3},
                                                {"from": 1, "to": 3}])")
            << QString("links[2]");
        QTest::newRow("doubled id")
            << QByteArray(R"({"type": "pingala-map", "format": 1, "root": 1, "nodes": [
                {"id": 1, "name": "A", "kind": "router", "x": 0, "y": 0},
                {"id": 1, "name": "B", "kind": "router", "x": 0, "y": 0}]})")
            << QString("nodes[1].id");
        QTest::newRow("unknown kind")
            << QByteArray(R"({"type": "pingala-map", "format": 1, "root": 1, "nodes": [
                {"id": 1, "name": "A", "kind": "toaster", "x": 0, "y": 0}]})")
            << QString("nodes[0].kind");
        QTest::newRow("far away")
            << QByteArray(R"({"type": "pingala-map", "format": 1, "root": 1, "nodes": [
                {"id": 1, "name": "A", "kind": "router", "x": 1e300, "y": 0}]})")
            << QString("nodes[0].x");
        QTest::newRow("huge items")
            << mapWith(R"("root": 1, "itemPercent": 9000)") << QString("itemPercent");
        QTest::newRow("too quick")
            << QByteArray(R"({"type": "pingala-map", "format": 1, "root": 1, "nodes": [
                {"id": 1, "name": "A", "kind": "router", "x": 0, "y": 0, "intervalMs": 1}]})")
            << QString("nodes[0].intervalMs");
        QTest::newRow("maintenance in words")
            << QByteArray(R"({"type": "pingala-map", "format": 1, "root": 1, "nodes": [
                {"id": 1, "name": "A", "kind": "router", "x": 0, "y": 0,
                 "maintenance": "yes"}]})")
            << QString("nodes[0].maintenance");
        const auto parts = [](const QByteArray &second, const QByteArray &third) {
            return QByteArray(R"({"type": "pingala-map", "format": 1, "root": 1, "nodes": [
                {"id": 1, "name": "A", "kind": "server", "x": 0, "y": 0},
                {"id": 2, "name": "B", "kind": "ilo", "x": 0, "y": 0)")
                   + second + R"(},
                {"id": 3, "name": "C", "kind": "ilo", "x": 0, "y": 0)" + third + "}]}";
        };
        QTest::newRow("part of nothing")
            << parts(R"(, "partOf": 9)", "") << QString("nodes[1].partOf");
        QTest::newRow("part of itself")
            << parts(R"(, "partOf": 2)", "") << QString("nodes[1].partOf");
        QTest::newRow("part of a part")
            << parts(R"(, "partOf": 1)", R"(, "partOf": 2)") << QString("nodes[2].partOf");
        QTest::newRow("flat area")
            << mapWith(R"("root": 1, "areas": [{"x": 0, "y": 0, "width": 0, "height": 5}])")
            << QString("areas[0].width");
    }

    void rejectsWrongMaps()
    {
        QFETCH(QByteArray, data);
        QFETCH(QString, place);
        NetworkMap map;
        map.root = 77;
        QString error;
        QVERIFY(!parseMap(data, map, error));
        QVERIFY(!error.isEmpty());
        QVERIFY2(error.contains(place), qPrintable(error));
        QCOMPARE(map.root, 77); // left as it was
    }

    void readsParts()
    {
        NetworkMap map;
        QString error;
        QVERIFY2(parseMap(R"({"type": "pingala-map", "format": 1, "root": 1,
                              "itemPercent": 200, "nodes": [
            {"id": 1, "name": "A", "kind": "server", "x": 10, "y": 20},
            {"id": 2, "name": "B", "kind": "ilo", "x": 0, "y": 0, "partOf": 1},
            {"id": 3, "name": "C", "kind": "switch", "x": -100, "y": 50}],
            "links": [{"from": 1, "to": 3}, {"from": 3, "to": 2}]})",
                          map, error),
                 qPrintable(error));
        QCOMPARE(map.nodes.at(1).partOf, 1);
        QVERIFY(map.nodes.at(2).kind == NodeKind::Switch);
        // At the size of the map.
        const QPointF part =
            QPointF(10, 20) + QPointF(0, 2 * (drawingBottom(NodeKind::Server) + PART_HALF_HEIGHT));
        QCOMPARE(map.nodes.at(1).position, part);
        // "====": beside the link of the whole, to the whole, on the side of
        // the part.
        const QLineF whole(10, 20, -100, 50);
        QCOMPARE(linkLine(map, map.links.at(0)), whole);
        const QLineF pair = linkLine(map, map.links.at(1)); // from the switch
        QCOMPARE(pair.p2() - pair.p1(), whole.p1() - whole.p2()); // parallel
        const QPointF apart = pair.p2() - whole.p1();
        QVERIFY(std::abs(std::hypot(apart.x(), apart.y()) - 2 * PAIR_GAP) < 1e-9);
        QVERIFY(apart.y() > 0); // towards the part
        // Without a link of the whole there, a plain line to the part.
        map.links.removeFirst();
        QCOMPARE(linkLine(map, map.links.at(0)), QLineF(QPointF(-100, 50), part));
    }

    void findsParents()
    {
        NetworkMap map;
        QString error;
        // The link is written from the far end: its direction means nothing.
        QVERIFY(parseMap(mapWith(R"("root": 1, "links": [{"from": 2, "to": 1}])"), map, error));
        const QHash<int, int> parents = nodeParents(map);
        QCOMPARE(parents.size(), 3);
        QCOMPARE(parents.value(1), NO_NODE);
        QCOMPARE(parents.value(2), 1);
        QCOMPARE(parents.value(3), NO_NODE); // not linked to the root
    }

    void findsSameAddresses()
    {
        const auto mapOf = [](const QStringList &hosts) {
            NetworkMap map;
            for (const QString &host : hosts) {
                MapNode node;
                node.id = int(map.nodes.size()) + 1;
                node.host = host;
                map.nodes.append(node);
            }
            return map;
        };
        QList<QList<int>> groups = sameHostNodes(
            mapOf({"10.0.0.1", "a.lan", "", "10.0.0.2", " A.LAN", "", "10.0.0.1"}));
        QCOMPARE(groups.size(), 2); // not the nodes with no address
        QCOMPARE(groups.at(0), (QList<int>{1, 7}));
        QCOMPARE(groups.at(1), (QList<int>{2, 5}));
        QCOMPARE(ipv4Of(QStringLiteral("a.lan")), 0u);
        QCOMPARE(ipv4Of(QStringLiteral(" 10.0.0.1 ")), 0x0A000001u);

        // An address written otherwise is the one it is pinged as.
        const quint32 address = ipv4Of(QStringLiteral("010.0.0.1"));
        QVERIFY(address != 0);
        const QString plain = QStringLiteral("%1.%2.%3.%4")
                                  .arg(address >> 24)
                                  .arg((address >> 16) & 0xFF)
                                  .arg((address >> 8) & 0xFF)
                                  .arg(address & 0xFF);
        groups = sameHostNodes(mapOf({"010.0.0.1", plain}));
        QCOMPARE(groups, (QList<QList<int>>{{1, 2}}));
    }

    void reportsUnreadableFile()
    {
        QTemporaryDir folder;
        NetworkMap map;
        QString error;
        const QString path = folder.filePath(QStringLiteral("none.json"));
        QVERIFY(!MapFile::read(path, map, error));
        QVERIFY(error.startsWith(path));
        error.clear();
        QVERIFY(!MapFile::read(folder.path(), map, error)); // a folder
        QVERIFY(!error.isEmpty());
    }

    void failedBackupLeavesFormerOne()
    {
        QTemporaryDir folder;
        // Something that is there and cannot be read as a file.
        const QString path = folder.filePath(QStringLiteral("a.json"));
        QVERIFY(QDir().mkpath(path));
        const QString backup = JsonFile::backupPath(path);
        QVERIFY(QDir().mkpath(QFileInfo(backup).absolutePath()));
        QFile former(backup);
        QVERIFY(former.open(QIODevice::WriteOnly));
        former.write("former");
        former.close();
        QString error;
        QVERIFY(!JsonFile::backUp(path, error));
        QVERIFY(!error.isEmpty());
        QVERIFY(former.open(QIODevice::ReadOnly));
        QCOMPARE(former.readAll(), QByteArray("former"));
    }

    void wayBackHasNoMarks()
    {
        QTemporaryDir folder;
        const QString path = folder.filePath(QStringLiteral("a.json"));
        NetworkMap map;
        for (const NodeKind kind : {NodeKind::Uplink, NodeKind::Switch}) {
            MapNode node;
            node.id = int(map.nodes.size()) + 1;
            node.name = QStringLiteral("N");
            node.kind = kind;
            node.maintenance = true;
            node.noAlarm = true;
            node.roundTheClock = true;
            map.nodes.append(node);
        }
        map.root = 1;
        QString error;
        QVERIFY2(MapFile::write(path, map, error), qPrintable(error));
        NetworkMap again;
        QVERIFY2(MapFile::read(path, again, error), qPrintable(error));
        QVERIFY(!again.nodes.at(0).maintenance && !again.nodes.at(0).noAlarm && !again.nodes.at(0).roundTheClock);
        QVERIFY(again.nodes.at(1).noAlarm);
        QVERIFY(again.nodes.at(1).maintenance && again.nodes.at(1).roundTheClock);
    }

    void makesWebAddresses()
    {
        MapNode node;
        node.host = QStringLiteral("10.0.0.1");
        QCOMPARE(webUrl(node).toString(), QStringLiteral("http://10.0.0.1"));
        node.https = true;
        node.webPort = 8006;
        QCOMPARE(webUrl(node).toString(), QStringLiteral("https://10.0.0.1:8006"));
    }

    void writesMap()
    {
        QTemporaryDir folder;
        const QString path = folder.filePath(QStringLiteral("a.json"));
        const QString backup = JsonFile::backupPath(path);
        QCOMPARE(backup, folder.filePath(QStringLiteral("bak/a.json.bak")));
        NetworkMap map;
        QString error;
        QVERIFY(JsonFile::backUp(path, error)); // nothing to keep yet
        QVERIFY2(MapFile::write(path, map, error), qPrintable(error)); // an empty one
        QVERIFY(!QFile::exists(backup));
        QVERIFY2(JsonFile::backUp(path, error), qPrintable(error));

        QVERIFY(parseMap(mapWith(R"("root": 2, "links": [{"from": 2, "to": 1, "label": "1G"}],
                                    "areas": [{"title": "T", "x": 1, "y": 2,
                                               "width": 3, "height": 4}])"),
                         map, error));
        QCOMPARE(map.itemPercent, USUAL_ITEM_PERCENT);
        QCOMPARE(map.links.at(0).labelPlace, PLACE_MIDDLE);
        QCOMPARE(map.areas.at(0).titleY, PLACE_BEFORE);
        map.links[0].labelPlace = 80;
        map.links[0].bends = {QPointF(40, 60), QPointF(-20, 0)};
        map.areas[0].titleX = PLACE_AFTER;
        map.areas[0].titleY = 20;
        map.itemPercent = 150;
        map.nodes[1].limits.intervalMs = 10000;
        map.nodes[1].limits.lossPercent = 0;
        map.nodes[1].https = true;
        map.nodes[1].webPort = 8006;
        QVERIFY(!map.nodes.at(1).maintenance);
        map.nodes[1].maintenance = true;
        QVERIFY(!map.nodes.at(1).roundTheClock);
        map.nodes[1].roundTheClock = true;
        QCOMPARE(map.nodes.at(0).branch, NO_BRANCH);
        map.nodes[0].branch = 23;
        map.nodes[0].pillPercent = 150;
        map.nodes[2].kind = NodeKind::Uplink;
        map.nodes[1].kind = NodeKind::Ilo; // the last of the kinds
        map.nodes[1].partOf = map.nodes.at(0).id;
        placeParts(map);
        QVERIFY(!map.isMain);
        map.isMain = true;
        QVERIFY2(MapFile::write(path, map, error), qPrintable(error));
        NetworkMap again;
        QVERIFY2(MapFile::read(path, again, error), qPrintable(error));
        QCOMPARE(again.root, 2);
        QVERIFY(again.isMain);
        QCOMPARE(again.itemPercent, 150);
        QVERIFY(again.nodes == map.nodes);
        QVERIFY(again.areas == map.areas);
        QVERIFY(again.links == map.links);
        QCOMPARE(again.links.at(0).from, 2);
        QCOMPARE(again.links.at(0).label, QStringLiteral("1G"));
        QVERIFY(MapFile::read(backup, again, error));
        QVERIFY(again.nodes.isEmpty()); // the one backed up

        // One that could not be read again leaves the file as it was.
        map.nodes[0].name.clear();
        QVERIFY(!MapFile::write(path, map, error));
        QVERIFY(MapFile::read(path, again, error));
        QCOMPARE(again.nodes.size(), 3);
    }

    void readsExample()
    {
        NetworkMap map;
        QString error;
        QVERIFY2(MapFile::read(QStringLiteral(PINGALA_SOURCE_DIR "/examples/map.json"), map, error),
                 qPrintable(error));
        QCOMPARE(map.nodes.size(), 10);
    }
};

QTEST_GUILESS_MAIN(TestNetworkMap)
#include "test_networkmap.moc"
