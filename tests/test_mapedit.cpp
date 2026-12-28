#include "mapedit.h"

#include <QtTest>

using namespace pingala;

namespace {

// Nodes 1 - 2 - 3 in a row, node 4 apart, and one area.
NetworkMap sampleMap()
{
    NetworkMap map;
    for (int i = 0; i < 4; ++i) {
        MapNode node;
        node.name = QStringLiteral("N");
        node.position = QPointF(i * 100, 0);
        addNode(map, node);
    }
    map.links = {MapLink{1, 2, QString()}, MapLink{2, 3, QStringLiteral("x")}};
    map.areas = {MapArea{QStringLiteral("A"), QRectF(0, 0, 50, 50)}};
    return map;
}

} // namespace

class TestMapEdit : public QObject
{
    Q_OBJECT

private slots:
    void numbersNodes()
    {
        NetworkMap map = sampleMap();
        QCOMPARE(map.root, 1);
        QCOMPARE(map.nodes.last().id, 4);
        removeParts(map, MapSelection{{2}, {}, {}});
        const int id = addNode(map, MapNode());
        QVERIFY(id != 1 && id != 3 && id != 4);
        QCOMPARE(map.root, 1);
    }

    void makesShortcuts()
    {
        NetworkMap map = sampleMap();
        const int id = addShortcut(map, 2, QPointF(0, 100));
        QVERIFY(id != NO_NODE);
        const MapNode shortcut = map.nodes.at(nodeIndex(map, id));
        QVERIFY(shortcut.isShortcut());
        QCOMPARE(shortcut.shortcutOf, map.nodes.at(nodeIndex(map, 2)).key);
        QVERIFY(!canHaveShortcut(map, id));
        QVERIFY(!canLink(map, 4, id));
        QCOMPARE(map.root, 1);

        // It goes with its node, but not when the node only moves to another map.
        NetworkMap left = map;
        NetworkMap other;
        transferParts(left, other, MapSelection{{2}, {}, {}}, 20);
        QVERIFY(nodeIndex(left, id) >= 0);
        QCOMPARE(other.nodes.first().key, shortcut.shortcutOf);
        removeParts(map, MapSelection{{2}, {}, {}});
        QVERIFY(nodeIndex(map, id) < 0);
    }

    void splitsAreas()
    {
        NetworkMap map = sampleMap();
        MapArea area;
        area.title = QStringLiteral("Office");
        // Around the node 2, which hangs on the root and has nodes behind it.
        area.rect = QRectF(map.nodes.at(nodeIndex(map, 2)).position - QPointF(10, 10),
                           QSizeF(20, 20));
        map.areas = {area};
        QVERIFY(canSplitArea(map, 0));
        QVERIFY(!canSplitArea(map, 1));

        NetworkMap branch;
        MapNode back;
        back.kind = NodeKind::Uplink;
        addNode(branch, back);
        const AreaSplit split = splitArea(map, branch, 0, 1, QStringLiteral("Office"), 20);
        QVERIFY(map.areas.isEmpty());
        QVERIFY(branch.areas.isEmpty());
        QVERIFY(nodeIndex(map, 2) < 0);
        QCOMPARE(map.nodes.at(nodeIndex(map, split.pill)).branch, 1);
        QCOMPARE(split.cutLinks, 0);
        QCOMPARE(nodeParents(map).value(split.pill), 1);
        // What hung below the area is linked by a mark.
        const MapNode &below = map.nodes.at(nodeIndex(map, 3));
        QCOMPARE(nodeParents(map).value(3), NO_NODE);
        QVERIFY(!below.markTo.isEmpty());
        QVERIFY(std::any_of(branch.nodes.cbegin(), branch.nodes.cend(),
                            [&below](const MapNode &node) { return node.key == below.markTo; }));
        QCOMPARE(branch.links.size(), 1);
        QCOMPARE(branch.links.first().from, uplinkNode(branch));
    }

    void refusesRings()
    {
        const NetworkMap map = sampleMap();
        QVERIFY(canLink(map, 1, 4));
        QVERIFY(canLink(map, 4, 3));
        QVERIFY(!canLink(map, 1, 3));
        QVERIFY(!canLink(map, 1, 2));
        QVERIFY(!canLink(map, 1, 1));
        QVERIFY(!canLink(map, 4, 4));
        QVERIFY(!canLink(map, 1, 9));
        QVERIFY(!canLink(map, 1, NO_NODE));
    }

    void keepsHalvesTogether()
    {
        NetworkMap map = sampleMap();
        map.nodes[2].partOf = 1; // node 3 beside node 1
        placeParts(map);
        // Right under the drawing of the whole.
        const double below = drawingBottom(map.nodes.at(0).kind) + PART_HALF_HEIGHT;
        QCOMPARE(map.nodes.at(2).position, QPointF(0, below));
        // Either half moves both.
        moveParts(map, MapSelection{{3}, {}, {}}, QPointF(10, 0));
        QCOMPARE(map.nodes.at(0).position, QPointF(10, 0));
        QCOMPARE(map.nodes.at(2).position, QPointF(10, below));
        moveParts(map, MapSelection{{1}, {}, {}}, QPointF(0, 5));
        QCOMPARE(map.nodes.at(2).position, QPointF(10, below + 5));

        // A second part under the first.
        NetworkMap stacked = map;
        stacked.nodes[3].partOf = 1;
        placeParts(stacked);
        QCOMPARE(partIndex(stacked, stacked.nodes.at(3)), 1);
        QCOMPARE(stacked.nodes.at(3).position,
                 QPointF(10, below + 5 + 2 * PART_HALF_HEIGHT));
        QCOMPARE(partIndex(stacked, stacked.nodes.at(0)), -1);

        // Copied together, the copies are halves of one body; alone, not.
        NetworkMap copied = map;
        const MapSelection both = copyParts(copied, MapSelection{{1, 3}, {}, {}}, QPointF(0, 100));
        int copyOfWhole = NO_NODE;
        int copyOfPart = NO_NODE;
        for (int id : both.nodes) {
            const MapNode &copy = copied.nodes.at(nodeIndex(copied, id));
            (copy.partOf == NO_NODE ? copyOfWhole : copyOfPart) = id;
        }
        QVERIFY(copyOfWhole != NO_NODE && copyOfPart != NO_NODE);
        QCOMPARE(copied.nodes.at(nodeIndex(copied, copyOfPart)).partOf, copyOfWhole);
        copied = map;
        const MapSelection alone = copyParts(copied, MapSelection{{3}, {}, {}}, QPointF(0, 100));
        QCOMPARE(copied.nodes.at(nodeIndex(copied, *alone.nodes.constBegin())).partOf, NO_NODE);

        // The whole gone, the part is a node of its own.
        removeParts(map, MapSelection{{1}, {}, {}});
        QCOMPARE(map.nodes.at(nodeIndex(map, 3)).partOf, NO_NODE);
    }

    void transfersParts()
    {
        NetworkMap from;
        for (int i = 0; i < 3; ++i)
            addNode(from, MapNode());
        from.links = {MapLink{1, 2, {}}, MapLink{2, 3, {}}};
        NetworkMap to;
        MapNode back;
        back.kind = NodeKind::Uplink;
        addNode(to, back);

        const MapSelection parts = movableParts(from, MapSelection{{2, 3}, {0}, {}});
        QCOMPARE(parts.nodes, QSet<int>({2, 3}));
        QCOMPARE(transferParts(from, to, parts, 20).cutLinks, 0);

        // The link across becomes a mark, in the place of one to the way back.
        QCOMPARE(to.nodes.at(1).markTo, from.nodes.at(0).key);
        QCOMPARE(int(from.nodes.size()), 1);
        QVERIFY(from.links.isEmpty());
        QCOMPARE(int(to.nodes.size()), 3);
        // The link between them.
        QCOMPARE(int(to.links.size()), 1);
    }

    void removesParts()
    {
        NetworkMap map = sampleMap();
        removeParts(map, MapSelection{{1}, {}, {0}});
        QCOMPARE(map.nodes.size(), 3);
        QCOMPARE(map.root, 2);
        QCOMPARE(map.links.size(), 1);
        QCOMPARE(map.links.at(0).from, 2);
        QVERIFY(map.areas.isEmpty());
        removeParts(map, MapSelection{{}, {0}, {}});
        QVERIFY(map.links.isEmpty());
        QCOMPARE(map.nodes.size(), 3);
        removeParts(map, MapSelection{{2, 3, 4}, {}, {}});
        QCOMPARE(map.root, NO_NODE);
    }

    void movesTogetherWithinLimits()
    {
        NetworkMap map = sampleMap();
        const MapSelection parts{{1, 2}, {}, {0}};
        moveParts(map, parts, QPointF(20, 40));
        QCOMPARE(map.nodes.at(0).position, QPointF(20, 40));
        QCOMPARE(map.nodes.at(2).position, QPointF(200, 0));
        QCOMPARE(map.areas.at(0).rect, QRectF(20, 40, 50, 50));
        moveParts(map, parts, QPointF(10 * MAX_COORDINATE, 0));
        QCOMPARE(map.nodes.at(1).position, QPointF(MAX_COORDINATE, 40));
        QCOMPARE(map.nodes.at(0).position, QPointF(MAX_COORDINATE - 100, 40));
    }

    void restingMapKeepsWayToRoundTheClock()
    {
        // 1 - 2 - 3, and 4 beside 3 behind 2.
        NetworkMap map;
        map.root = 1;
        for (int id = 1; id <= 4; ++id) {
            MapNode node;
            node.id = id;
            node.host = QString::number(id);
            map.nodes.append(node);
        }
        map.links = {MapLink{1, 2, QString()}, MapLink{2, 3, QString()},
                     MapLink{2, 4, QString()}};
        const auto asked = [&map] {
            QSet<int> ids;
            for (const MapNode &node : restingMap(map).nodes) {
                if (!node.host.isEmpty())
                    ids.insert(node.id);
            }
            return ids;
        };
        QVERIFY(asked().isEmpty());
        map.nodes[2].roundTheClock = true;
        QCOMPARE(asked(), (QSet<int>{1, 2, 3}));
        map.nodes[0].roundTheClock = true;
        map.nodes[2].roundTheClock = false;
        QCOMPARE(asked(), QSet<int>{1});
        QCOMPARE(map.nodes.at(3).host, QStringLiteral("4"));
    }

    void copiesWithLinksBetween()
    {
        NetworkMap map = sampleMap();
        const MapSelection copies =
            copyParts(map, MapSelection{{2, 3}, {}, {0}}, QPointF(0, 100));
        QCOMPARE(copies.nodes.size(), 2);
        QCOMPARE(map.nodes.size(), 6);
        QCOMPARE(map.links.size(), 4);
        QCOMPARE(map.links.at(2).label, QStringLiteral("x"));
        QVERIFY(copies.nodes.contains(map.links.at(2).from));
        // The copy of 2 hangs on 1, as 2 does; that link is no copy.
        QCOMPARE(map.links.at(3).from, 1);
        QVERIFY(copies.nodes.contains(map.links.at(3).to));
        QCOMPARE(map.links.at(3).to, map.links.at(2).from);
        QCOMPARE(copies.links, QSet<int>{2});
        QCOMPARE(map.areas.size(), 2);
        QCOMPARE(map.areas.at(1).rect, QRectF(0, 100, 50, 50));
        QCOMPARE(map.nodes.at(1).position, QPointF(100, 0));
    }

    void wayBackIsNotCopied()
    {
        NetworkMap map = sampleMap();
        map.nodes[0].kind = NodeKind::Uplink;
        const MapSelection wayBack{{1}, {}, {}};
        QVERIFY(!hasCopyable(map, wayBack));
        QVERIFY(copyParts(map, wayBack, QPointF(0, 100)).isEmpty());
        QCOMPARE(map.nodes.size(), 4);

        const MapSelection both{{1, 2}, {}, {}};
        QVERIFY(hasCopyable(map, both));
        const MapSelection copies = copyParts(map, both, QPointF(0, 100));
        QCOMPARE(copies.nodes.size(), 1);
        QCOMPARE(map.nodes.size(), 5);
        // Hung on the way back there is.
        QCOMPARE(map.links.size(), 3);
        QCOMPARE(map.links.last().from, 1);
        QCOMPARE(map.links.last().to, *copies.nodes.constBegin());
        QVERIFY(hasCopyable(map, MapSelection{{}, {}, {0}}));
        QVERIFY(!hasCopyable(map, MapSelection{{}, {0}, {}}));
    }

    void allowsKinds()
    {
        NetworkMap map = sampleMap();
        QVERIFY(canBeOfKind(map, 1, NodeKind::Uplink)); // there is none yet
        map.nodes[2].kind = NodeKind::Ilo;
        map.nodes[2].partOf = 2;
        QVERIFY(!canBeOfKind(map, 2, NodeKind::Uplink)); // it has a part
        QVERIFY(canBeOfKind(map, 2, NodeKind::Server));
        map.nodes[3].branch = 7;
        QVERIFY(!canBeOfKind(map, 4, NodeKind::Ilo));
        QVERIFY(!canBeOfKind(map, 4, NodeKind::Interface));
        QVERIFY(!canBeOfKind(map, 4, NodeKind::Router));
        QVERIFY(!canBeOfKind(map, 4, NodeKind::Uplink));
        QVERIFY(canBeOfKind(map, 4, NodeKind::Other)); // its own
        map.nodes[0].kind = NodeKind::Uplink;
        QVERIFY(canBeOfKind(map, 1, NodeKind::Uplink)); // it is that one
        QVERIFY(!canBeOfKind(map, 3, NodeKind::Uplink));
        removeParts(map, MapSelection{{1}, {}, {}});
        QVERIFY(canBeOfKind(map, 3, NodeKind::Uplink)); // made again
    }

    void copyLeadsToNoBranch()
    {
        NetworkMap map = sampleMap();
        map.nodes[0].branch = 7;
        map.nodes[0].host = QStringLiteral("10.0.0.1");
        const MapSelection copies = copyParts(map, MapSelection{{1}, {}, {}}, QPointF(0, 100));
        const int copy = *copies.nodes.constBegin();
        QCOMPARE(map.nodes.at(nodeIndex(map, copy)).branch, NO_BRANCH);
        QCOMPARE(map.nodes.at(nodeIndex(map, copy)).host, QStringLiteral("10.0.0."));
        QCOMPARE(map.nodes.at(0).branch, 7);
        QCOMPARE(map.nodes.at(0).host, QStringLiteral("10.0.0.1"));
        QCOMPARE(map.links.size(), 2); // the root hangs on nothing
        map.nodes[2].host = QStringLiteral("sw.lan");
        // Node 3 hangs on 2, the other way round in its link.
        map.links[1] = MapLink{3, 2, QStringLiteral("y")};
        const MapSelection third = copyParts(map, MapSelection{{3}, {}, {}}, QPointF(0, 100));
        QCOMPARE(map.links.size(), 3);
        QCOMPARE(map.links.at(2).from, *third.nodes.constBegin());
        QCOMPARE(map.links.at(2).to, 2);
        QCOMPARE(map.links.at(2).label, QStringLiteral("y"));
        QVERIFY(map.nodes.last().host.isEmpty()); // nothing of a name
    }
};

QTEST_GUILESS_MAIN(TestMapEdit)
#include "test_mapedit.moc"
