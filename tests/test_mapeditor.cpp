#include "mapeditor.h"
#include "mapitems.h"
#include "propertiesdialog.h"
#include "theme.h"

#include <QComboBox>
#include <QLineEdit>
#include <QSignalSpy>
#include <QtTest>

#include <cmath>

using namespace pingala;

namespace {

// Nodes 1 and 2 linked, node 3 apart, all in a row, and an area below them.
NetworkMap sampleMap()
{
    NetworkMap map;
    for (int i = 0; i < 3; ++i) {
        MapNode node;
        node.name = QStringLiteral("N%1").arg(i + 1);
        node.position = QPointF(i * 400, 0);
        addNode(map, node);
    }
    map.links = {MapLink{1, 2, QString()}};
    map.areas = {MapArea{QString(), QRectF(0, 400, 200, 200)}};
    return map;
}

void drag(MapEditor &editor, const QPointF &from, const QPointF &to,
          Qt::KeyboardModifiers modifiers = Qt::NoModifier)
{
    editor.press(from, 1.0, modifiers);
    editor.move((from + to) / 2);
    editor.move(to);
    editor.release();
}

void click(MapEditor &editor, const QPointF &position,
           Qt::KeyboardModifiers modifiers = Qt::NoModifier)
{
    editor.press(position, 1.0, modifiers);
    editor.release();
}

} // namespace

class TestMapEditor : public QObject
{
    Q_OBJECT

private slots:
    void selects()
    {
        MapEditor editor;
        editor.open(sampleMap());
        click(editor, QPointF(5, 5));
        QCOMPARE(editor.selection().nodes, QSet<int>{1});
        click(editor, QPointF(400, 0), Qt::ControlModifier);
        QCOMPARE(editor.selection().nodes, (QSet<int>{1, 2}));
        click(editor, QPointF(0, 0), Qt::ControlModifier);
        QCOMPARE(editor.selection().nodes, QSet<int>{2});
        click(editor, QPointF(200, 3)); // the link
        QCOMPARE(editor.selection().links, QSet<int>{0});
        QVERIFY(editor.selection().nodes.isEmpty());
        click(editor, QPointF(100, 400)); // the frame of the area
        QCOMPARE(editor.selection().areas, QSet<int>{0});
        click(editor, QPointF(100, 500)); // inside it
        QVERIFY(editor.selection().isEmpty());
        drag(editor, QPointF(-100, -100), QPointF(500, 100));
        QCOMPARE(editor.selection().nodes, (QSet<int>{1, 2}));
        QVERIFY(editor.undoStack().isClean());
    }

    void takenBackStepIsNotRedone()
    {
        MapEditor editor;
        editor.open(sampleMap());
        drag(editor, QPointF(3, 3), QPointF(3 + 108, 3 + 51));
        const NetworkMap moved = editor.map();
        editor.setMain(!moved.isMain);
        editor.takeBack();
        QCOMPARE(editor.map().isMain, moved.isMain);
        QVERIFY(!editor.undoStack().canRedo());
        QCOMPARE(editor.undoStack().count(), 1);
        editor.undo(); // the steps before stay
        QCOMPARE(editor.map().nodes.at(0).position, sampleMap().nodes.at(0).position);
    }

    void movesOnGridAndUndoes()
    {
        MapEditor editor;
        editor.open(sampleMap());
        drag(editor, QPointF(3, 3), QPointF(3 + 108, 3 + 51));
        QCOMPARE(editor.map().nodes.at(0).position, QPointF(100, 60));
        QCOMPARE(editor.undoStack().count(), 1);
        editor.undo();
        QCOMPARE(editor.map().nodes.at(0).position, QPointF(0, 0));
        editor.redo();
        QCOMPARE(editor.map().nodes.at(0).position, QPointF(100, 60));
        editor.undo();

        // A hand that trembles, and a drag given up, make no steps.
        drag(editor, QPointF(0, 0), QPointF(5, 0));
        editor.press(QPointF(0, 0), 1.0, Qt::NoModifier);
        editor.move(QPointF(300, 0));
        QCOMPARE(editor.shownMap().nodes.at(0).position, QPointF(300, 0));
        editor.cancel();
        editor.release();
        QCOMPARE(editor.shownMap().nodes.at(0).position, QPointF(0, 0));
        QVERIFY(editor.undoStack().isClean());
    }

    void marksMain()
    {
        MapEditor editor;
        editor.open(sampleMap());
        editor.setMain(true);
        QVERIFY(editor.map().isMain);
        const int steps = editor.undoStack().count();
        editor.setMain(true);
        QCOMPARE(editor.undoStack().count(), steps);
        editor.undo();
        QVERIFY(!editor.map().isMain);
    }

    void enlargesItems()
    {
        MapEditor editor;
        editor.open(sampleMap());
        // Outside a node of the usual size, away from its link: the handle
        // at the end of a link selected would take the press.
        const QPointF beside(-60, 0);
        click(editor, beside);
        QVERIFY(editor.selection().nodes.isEmpty());
        editor.enlargeItems(4);
        QCOMPARE(editor.map().itemPercent, 200);
        click(editor, beside);
        QCOMPARE(editor.selection().nodes, QSet<int>{1});
        editor.enlargeItems(100);
        QCOMPARE(editor.map().itemPercent, MAX_ITEM_PERCENT);
        const int steps = editor.undoStack().count();
        editor.enlargeItems(1);
        QCOMPARE(editor.undoStack().count(), steps);
        editor.undo();
        QCOMPARE(editor.map().itemPercent, 200);
    }

    void links()
    {
        MapEditor editor;
        editor.open(sampleMap());
        // From node 2: the pointer goes with no button down, then clicks.
        const auto link = [&editor](const QPointF &to) {
            click(editor, QPointF(400, 0));
            editor.startLink();
            editor.move(to);
            click(editor, to);
        };
        link(QPointF(0, 0)); // a ring
        link(QPointF(600, 300)); // to nowhere
        QCOMPARE(editor.map().links.size(), 1);
        link(QPointF(800, 0));
        QCOMPARE(editor.map().links.size(), 2);
        QCOMPARE(editor.map().links.at(1).to, 3);
        QCOMPARE(editor.selection().links, QSet<int>{1});
        editor.undo();
        click(editor, QPointF(400, 0));
        editor.startLink();
        editor.cancel();
        click(editor, QPointF(800, 0));
        QCOMPARE(editor.map().links.size(), 1);
    }

    void lockingLetsGo()
    {
        MapEditor editor;
        editor.open(sampleMap());
        click(editor, QPointF(400, 0));
        editor.startLink();
        editor.setLocked(true);
        QVERIFY(editor.selection().isEmpty());
        editor.setLocked(false);
        click(editor, QPointF(800, 0)); // selects, the link was given up
        QCOMPARE(editor.map().links.size(), 1);
        QCOMPARE(editor.selection().nodes, QSet<int>{3});
    }

    void addsNodesAndAreas()
    {
        MapEditor editor;
        editor.open(NetworkMap());
        editor.selectForMenu(QPointF(47, -12), 1.0);
        editor.addNodeAtMenu();
        QCOMPARE(editor.map().nodes.size(), 1);
        QCOMPARE(editor.map().nodes.at(0).position, QPointF(40, -20));
        QCOMPARE(editor.map().root, editor.map().nodes.at(0).id);

        editor.selectForMenu(QPointF(301, 398), 1.0);
        editor.addAreaAtMenu();
        editor.endMenu(true); // as the window does
        QCOMPARE(editor.map().areas.at(0).rect, QRectF(300, 400, 240, 160));
        QCOMPARE(editor.selection().areas, QSet<int>{0});
        // To a smaller one, by the corner.
        drag(editor, QPointF(540, 560), QPointF(500, 500));
        QCOMPARE(editor.map().areas.at(0).rect, QRectF(300, 400, 200, 100));
        // By the handle in its corner.
        drag(editor, QPointF(500, 500), QPointF(560, 540));
        QCOMPARE(editor.map().areas.at(0).rect, QRectF(300, 400, 260, 140));

        // By the handles of its sides, not past each other.
        drag(editor, QPointF(300, 470), QPointF(260, 490));
        QCOMPARE(editor.map().areas.at(0).rect, QRectF(260, 400, 300, 140));
        drag(editor, QPointF(410, 400), QPointF(410, 900));
        QCOMPARE(editor.map().areas.at(0).rect, QRectF(260, 520, 300, 20));
        editor.undo();
        // The inside moves it while it is selected; a click there lets it go.
        drag(editor, QPointF(400, 480), QPointF(440, 460));
        QCOMPARE(editor.map().areas.at(0).rect, QRectF(300, 380, 300, 140));
        click(editor, QPointF(440, 460));
        QVERIFY(editor.selection().isEmpty());
        // The frame beside the handles moves it at once, selected or not.
        drag(editor, QPointF(600, 410), QPointF(640, 410));
        QCOMPARE(editor.map().areas.at(0).rect, QRectF(340, 380, 300, 140));
        drag(editor, QPointF(400, 520), QPointF(400, 560));
        QCOMPARE(editor.map().areas.at(0).rect, QRectF(340, 420, 300, 140));
        click(editor, QPointF(400, 560)); // a click there keeps it selected
        QCOMPARE(editor.selection().areas, QSet<int>{0});

        editor.removeSelected();
        QVERIFY(editor.map().areas.isEmpty());
        editor.undo();
        QCOMPARE(editor.selection().areas, QSet<int>{0});
    }

    void changesProperties()
    {
        MapEditor editor;
        editor.open(sampleMap());
        click(editor, QPointF(400, 0));
        // The field that holds this text, or shows it while empty.
        const auto field = [](const PropertiesDialog &dialog, const QString &text) {
            const QList<QLineEdit *> fields = dialog.findChildren<QLineEdit *>();
            for (QLineEdit *field : fields) {
                if (field->text() == text
                    || (field->text().isEmpty() && field->placeholderText() == text))
                    return field;
            }
            return static_cast<QLineEdit *>(nullptr);
        };

        PropertiesDialog untouched(&editor, MonitorConfig());
        untouched.accept();
        QCOMPARE(untouched.result(), int(QDialog::Accepted));
        QVERIFY(editor.undoStack().isClean());

        PropertiesDialog dialog(&editor, MonitorConfig());
        QLineEdit *name = field(dialog, QStringLiteral("N2"));
        QLineEdit *interval = field(dialog, QStringLiteral("10"));
        QLineEdit *misses = field(dialog, QStringLiteral("3"));
        QVERIFY(name && interval && misses);
        name->setText(QStringLiteral(" "));
        dialog.accept();
        QVERIFY(dialog.result() != int(QDialog::Accepted));
        name->setText(QStringLiteral(" Core "));
        interval->setText(QStringLiteral("0.1")); // too quick
        dialog.accept();
        QVERIFY(dialog.result() != int(QDialog::Accepted));
        QVERIFY(editor.undoStack().isClean());
        interval->setText(QStringLiteral("2,5"));
        misses->setText(QStringLiteral("7"));
        dialog.accept();
        QCOMPARE(dialog.result(), int(QDialog::Accepted));
        QCOMPARE(editor.undoStack().count(), 1); // all in one step
        QCOMPARE(editor.map().nodes.at(1).name, QStringLiteral("Core"));
        QCOMPARE(editor.map().nodes.at(1).limits.intervalMs, 2500);
        QCOMPARE(editor.map().nodes.at(1).limits.downAfter, 7);

        PropertiesDialog again(&editor, MonitorConfig());
        interval = field(again, QStringLiteral("2.5"));
        QVERIFY(interval);
        interval->clear();
        again.accept();
        QCOMPARE(editor.map().nodes.at(1).limits.intervalMs, COMMON_LIMIT);

        const MapNode node = editor.map().nodes.at(1);
        editor.changeNode(node, true);
        QCOMPARE(editor.map().root, 2);
    }

    void offersFittingKinds()
    {
        NetworkMap map = sampleMap();
        map.nodes[0].kind = NodeKind::Uplink;
        map.nodes[1].branch = 7;
        MapEditor editor;
        editor.open(map);
        click(editor, map.nodes.at(1).position);
        QCOMPARE(editor.selection().nodes, QSet<int>{map.nodes.at(1).id});
        PropertiesDialog dialog(&editor, MonitorConfig());
        QComboBox *kinds = nullptr;
        const QList<QComboBox *> boxes = dialog.findChildren<QComboBox *>();
        for (QComboBox *box : boxes) {
            if (box->findData(NO_NODE) < 0 || box->findText(QStringLiteral("Router")) >= 0)
                kinds = box; // the other one is "Part of"
        }
        QVERIFY(kinds);
        QCOMPARE(kinds->currentData().toInt(), int(map.nodes.at(1).kind));
        QCOMPARE(kinds->count(), 1); // a pill keeps its own
        dialog.accept(); // nothing has been changed
        QVERIFY(editor.undoStack().isClean());
    }

    void refusesSameAddress()
    {
        NetworkMap map = sampleMap();
        map.nodes[0].host = QStringLiteral("Core.lan");
        MapEditor editor;
        editor.open(map);
        click(editor, QPointF(400, 0));
        const QHash<QString, QString> taken = {{QStringLiteral("10.0.0.9"),
                                                QStringLiteral("Branch: SW")}};
        PropertiesDialog dialog(&editor, MonitorConfig(), taken);
        QLineEdit *host = nullptr;
        const QList<QLineEdit *> fields = dialog.findChildren<QLineEdit *>();
        for (QLineEdit *field : fields) {
            if (field->text().isEmpty() && field->placeholderText().isEmpty() && !host)
                host = field; // the first empty one: the address
        }
        QVERIFY(host);
        const auto isRed = [](const QLineEdit *field) {
            return field->palette().color(QPalette::Base) == color::WRONG_FIELD;
        };
        QVERIFY(!isRed(host));
        host->setText(QStringLiteral(" core.LAN ")); // of this map
        QVERIFY(isRed(host)); // while it is typed
        dialog.accept();
        QVERIFY(dialog.result() != int(QDialog::Accepted));
        host->setText(QStringLiteral("10.0.0.9")); // of another map
        dialog.accept();
        QVERIFY(dialog.result() != int(QDialog::Accepted));
        QVERIFY(editor.undoStack().isClean());
        host->setText(QStringLiteral("10.0.0.")); // not finished
        dialog.accept();
        QVERIFY(dialog.result() != int(QDialog::Accepted));
        QVERIFY(editor.undoStack().isClean());
        QVERIFY(isRed(host));
        host->clear();
        QVERIFY(!isRed(host));
        host->setText(QStringLiteral("10.0.0.2"));
        QVERIFY(!isRed(host));
        // Another field is only looked at on OK, and is red until it is changed.
        QLineEdit *name = fields.first();
        name->clear();
        QVERIFY(!isRed(name));
        dialog.accept();
        QVERIFY(dialog.result() != int(QDialog::Accepted));
        QVERIFY(isRed(name));
        name->setText(QStringLiteral("N2"));
        QVERIFY(!isRed(name));
        dialog.accept();
        QCOMPARE(dialog.result(), int(QDialog::Accepted));
        QCOMPARE(editor.map().nodes.at(1).host, QStringLiteral("10.0.0.2"));
    }

    void menuGivesSelectionBack()
    {
        MapEditor editor;
        editor.open(sampleMap());
        click(editor, QPointF(0, 0));
        editor.selectForMenu(QPointF(400, 0), 1.0);
        QCOMPARE(editor.selection().nodes, QSet<int>{2});
        editor.endMenu(false);
        QCOMPARE(editor.selection().nodes, QSet<int>{1});
        editor.selectForMenu(QPointF(400, 0), 1.0);
        editor.endMenu(true);
        QCOMPARE(editor.selection().nodes, QSet<int>{2});

        // Closed by a press on the map: the drag begun by it goes on.
        editor.selectForMenu(QPointF(0, 0), 1.0);
        editor.press(QPointF(200, 500), 1.0, Qt::NoModifier); // a side of the area
        editor.endMenu(false);
        QCOMPARE(editor.selection().areas, QSet<int>{0});
        editor.move(QPointF(260, 500));
        editor.release();
        QCOMPARE(editor.map().areas.at(0).rect, QRectF(60, 400, 200, 200));
    }

    void movesLabels()
    {
        NetworkMap map = sampleMap();
        map.links[0].label = QStringLiteral("1G");
        map.areas[0] = MapArea{QStringLiteral("A"), QRectF(0, 400, 400, 200)};
        MapEditor editor;
        editor.open(map);
        // Along the link only, whatever the hand does, and not past its end.
        drag(editor, QPointF(200, 0), QPointF(277, 60));
        const auto label = [&editor] {
            return linkLabelRect(editor.map().links.at(0),
                                 visibleLink(editor.map(), editor.map().links.at(0)), 1.0);
        };
        QVERIFY(std::abs(label().center().x() - 277) < 3);
        QCOMPARE(label().center().y(), 0.0);
        drag(editor, label().center(), QPointF(900, 0));
        QVERIFY(label().right()
                <= visibleLink(editor.map(), editor.map().links.at(0)).last().x() + 1e-9);
        QCOMPARE(editor.map().links.at(0).labelPlace, 100);
        QCOMPARE(editor.selection().links, QSet<int>{0});

        // From above the area to the inside, below and beside it.
        const auto title = [&editor] {
            return areaTitleRect(editor.map().areas.at(0), 1.0).center();
        };
        QVERIFY(title().y() < 400);
        drag(editor, title(), QPointF(200, 500));
        QCOMPARE(editor.map().areas.at(0).titleX, 50);
        QCOMPARE(editor.map().areas.at(0).titleY, 50);
        drag(editor, title(), QPointF(900, 900));
        QCOMPARE(editor.map().areas.at(0).titleX, 100);
        QCOMPARE(editor.map().areas.at(0).titleY, PLACE_AFTER);
        drag(editor, title(), QPointF(-100, 500));
        QCOMPARE(editor.map().areas.at(0).titleX, PLACE_BEFORE);
        QVERIFY(title().x() < 0);
        QCOMPARE(editor.map().areas.at(0).rect, QRectF(0, 400, 400, 200));
        editor.undo();
        QCOMPARE(editor.map().areas.at(0).titleY, PLACE_AFTER);
    }

    void bendsLinks()
    {
        MapEditor editor;
        editor.open(sampleMap());
        const auto bends = [&editor] { return editor.map().links.at(0).bends; };
        drag(editor, QPointF(200, 0), QPointF(203, 98)); // the line itself
        QCOMPARE(bends(), QList<QPointF>{QPointF(200, 100)});
        QCOMPARE(editor.selection().links, QSet<int>{0});
        QCOMPARE(editor.undoStack().count(), 1);
        drag(editor, QPointF(200, 100), QPointF(100, 100)); // the bend
        QCOMPARE(bends(), QList<QPointF>{QPointF(100, 100)});
        drag(editor, QPointF(250, 50), QPointF(300, 100)); // the piece after it
        QCOMPARE(bends(), (QList<QPointF>{QPointF(100, 100), QPointF(300, 100)}));
        // They go with both nodes, not with one.
        drag(editor, QPointF(400, 0), QPointF(400, 40));
        QCOMPARE(bends().last(), QPointF(300, 100));
        editor.undo();
        click(editor, QPointF(0, 0));
        click(editor, QPointF(400, 0), Qt::ControlModifier);
        drag(editor, QPointF(400, 0), QPointF(400, 40));
        QCOMPARE(bends(), (QList<QPointF>{QPointF(100, 140), QPointF(300, 140)}));
        editor.undo();
        // Back on the straight way it goes away.
        click(editor, QPointF(200, 100));
        drag(editor, QPointF(300, 100), QPointF(240, 60));
        QCOMPARE(bends(), QList<QPointF>{QPointF(100, 100)});
        editor.straightenLink(0);
        QVERIFY(bends().isEmpty());
        const int steps = editor.undoStack().count();
        drag(editor, QPointF(200, 0), QPointF(260, 4)); // along the line
        QVERIFY(bends().isEmpty());
        QCOMPARE(editor.undoStack().count(), steps);
        editor.undo();
        QCOMPARE(bends(), QList<QPointF>{QPointF(100, 100)});
    }

    void movesLinkToAnotherNode()
    {
        NetworkMap map = sampleMap();
        map.links[0].label = QStringLiteral("1G");
        map.links[0].labelPlace = 30;
        MapEditor editor;
        editor.open(map);
        click(editor, QPointF(250, 0));
        QCOMPARE(editor.selection().links, QSet<int>{0});
        // The end at node 2 goes to node 3; the text goes along.
        drag(editor, QPointF(371, 0), QPointF(800, 0));
        QCOMPARE(editor.map().links.size(), 1);
        QCOMPARE(editor.map().links.at(0).from, 1);
        QCOMPARE(editor.map().links.at(0).to, 3);
        QCOMPARE(editor.map().links.at(0).labelPlace, 30);
        // To nowhere, to its own other end and back to its node: no steps.
        drag(editor, QPointF(771, 0), QPointF(600, 300));
        drag(editor, QPointF(771, 0), QPointF(0, 0));
        drag(editor, QPointF(771, 0), QPointF(800, 10));
        QCOMPARE(editor.undoStack().count(), 1);
        // The release was lost: the next press starts afresh.
        editor.press(QPointF(771, 0), 1.0, Qt::NoModifier);
        editor.move(QPointF(500, 0));
        click(editor, QPointF(400, 0));
        QCOMPARE(editor.undoStack().count(), 1);
        QCOMPARE(editor.selection().nodes, QSet<int>{2});
        click(editor, QPointF(250, 0));
        // The other end.
        drag(editor, QPointF(29, 0), QPointF(400, 0));
        QCOMPARE(editor.map().links.at(0).from, 2);
        QCOMPARE(editor.map().links.at(0).to, 3);
        editor.undo();
        editor.undo();
        QVERIFY(editor.map().links == map.links);
    }

    void areaGoesWithItsNodes()
    {
        NetworkMap map = sampleMap();
        map.areas = {MapArea{QString(), QRectF(-200, -200, 400, 400)},
                     MapArea{QString(), QRectF(-180, -180, 60, 60)}, // inside the first
                     MapArea{QString(), QRectF(100, 100, 400, 400)}}; // crosses it
        MapEditor editor;
        editor.open(map);
        click(editor, QPointF(-200, -60)); // the left side
        QCOMPARE(editor.selection().areas, QSet<int>{0});
        drag(editor, QPointF(-100, 150), QPointF(-60, 210));
        QCOMPARE(editor.map().areas.at(0).rect, QRectF(-160, -140, 400, 400));
        QCOMPARE(editor.map().nodes.at(0).position, QPointF(40, 60));
        QCOMPARE(editor.map().areas.at(1).rect, QRectF(-140, -120, 60, 60));
        // What is outside stays, the link only gets longer.
        QCOMPARE(editor.map().areas.at(2).rect, QRectF(100, 100, 400, 400));
        QCOMPARE(editor.map().nodes.at(1).position, QPointF(400, 0));
        QCOMPARE(editor.map().links.size(), 1);
        QCOMPARE(editor.selection().areas, QSet<int>{0});
        // Resized, it moves nothing; and all of the drag is one step.
        drag(editor, QPointF(-160, 60), QPointF(-200, 60));
        QCOMPARE(editor.map().nodes.at(0).position, QPointF(40, 60));
        editor.undo();
        editor.undo();
        QVERIFY(editor.map().nodes == map.nodes);
        QVERIFY(editor.map().areas == map.areas);
    }

    void makesBranches()
    {
        NetworkMap map = sampleMap();
        map.nodes[0].host = QStringLiteral("10.0.0.1");
        MapEditor editor;
        editor.open(map);
        editor.makeBranch(1, 7, QStringLiteral("Office"), true);
        const MapNode door = editor.map().nodes.at(0);
        QCOMPARE(door.branch, 7);
        QCOMPARE(door.name, QStringLiteral("Office"));
        QCOMPARE(door.host, QStringLiteral("10.0.0.1"));
        QVERIFY(editor.map().links == map.links);
        QVERIFY(editor.map().isMain);
        QCOMPARE(editor.undoStack().count(), 1);
        editor.makeBranch(1, 8, QStringLiteral("Again"), true); // it leads to one
        QCOMPARE(editor.undoStack().count(), 1);
        editor.undo();
        QVERIFY(editor.map().nodes == map.nodes);
        QVERIFY(!editor.map().isMain);

        // Neither a part nor what has one.
        map.nodes[2].kind = NodeKind::Ilo;
        map.nodes[2].partOf = 2;
        QVERIFY(canLeadToBranch(map, 1));
        QVERIFY(!canLeadToBranch(map, 2));
        QVERIFY(!canLeadToBranch(map, 3));
    }

    void linksFirstNodeOfBranch()
    {
        NetworkMap map;
        MapNode back;
        back.name = QStringLiteral("Main");
        back.kind = NodeKind::Uplink;
        addNode(map, back);
        MapEditor editor;
        editor.open(map);
        editor.selectForMenu(QPointF(400, 0), 1.0);
        editor.addNodeAtMenu();
        QCOMPARE(editor.map().links.size(), 1);
        QCOMPARE(editor.map().links.at(0).from, 1);
        QCOMPARE(editor.map().links.at(0).to, 2);
        editor.selectForMenu(QPointF(800, 0), 1.0);
        editor.addNodeAtMenu(); // where it hangs is not known
        QCOMPARE(editor.map().nodes.size(), 3);
        QCOMPARE(editor.map().links.size(), 1);
        editor.undo();
        editor.undo();
        QVERIFY(editor.map().links.isEmpty());
        QCOMPARE(editor.map().nodes.size(), 1);
    }

    void resizesPill()
    {
        NetworkMap map = sampleMap();
        map.nodes[2].branch = 7;
        MapEditor editor;
        editor.open(map);
        const QPointF middle = map.nodes.at(2).position;
        const QRectF usual = nodeDrawingRect(map.nodes.at(2));
        click(editor, middle);
        drag(editor, middle + usual.bottomRight(), middle + 2 * usual.bottomRight());
        QCOMPARE(editor.map().nodes.at(2).pillPercent, 200);
        QCOMPARE(editor.map().nodes.at(2).position, middle);
        const QRectF large = nodeDrawingRect(editor.map().nodes.at(2));
        QVERIFY(qAbs(large.width() - 2 * usual.width()) < 1e-9);
        QVERIFY(qAbs(large.height() - 2 * usual.height()) < 1e-9);
        QCOMPARE(editor.undoStack().count(), 1);

        // Neither turned inside out nor too large.
        drag(editor, middle + large.topLeft(), middle + usual.bottomRight());
        QCOMPARE(editor.map().nodes.at(2).pillPercent, MIN_ITEM_PERCENT);
        const QRectF least = nodeDrawingRect(editor.map().nodes.at(2));
        drag(editor, middle + least.topRight(), middle + 100 * least.topRight());
        QCOMPARE(editor.map().nodes.at(2).pillPercent, MAX_ITEM_PERCENT);
        editor.undo();
        editor.undo();
        editor.undo();
        QVERIFY(editor.map().nodes == map.nodes);
    }

    void handlesComeFirst()
    {
        // A node covers the middle of the upper side, a link goes through the
        // right lower corner.
        NetworkMap map = sampleMap();
        map.areas[0].rect = QRectF(-100, -40, 200, 40);
        MapEditor editor;
        editor.open(map);
        click(editor, QPointF(-100, -20)); // the left side
        QCOMPARE(editor.selection().areas, QSet<int>{0});
        drag(editor, QPointF(0, -40), QPointF(0, -100));
        QCOMPARE(editor.map().areas.at(0).rect, QRectF(-100, -100, 200, 100));
        drag(editor, QPointF(100, 0), QPointF(160, 60));
        QCOMPARE(editor.map().areas.at(0).rect, QRectF(-100, -100, 260, 160));
        QCOMPARE(editor.map().nodes.at(0).position, QPointF(0, 0));

        // But not before a node whose middle is nearer: here a pixel is ten
        // units, and the end of the link is 38 from the node.
        click(editor, QPointF(250, 0));
        QCOMPARE(editor.selection().links, QSet<int>{0});
        editor.press(QPointF(400, 0), 10.0, Qt::NoModifier);
        editor.release();
        QCOMPARE(editor.selection().nodes, QSet<int>{2});
    }

    void asksForProperties()
    {
        MapEditor editor;
        editor.open(sampleMap());
        QSignalSpy wanted(&editor, &MapEditor::propertiesWanted);
        click(editor, QPointF(0, 0));
        editor.doubleClick(QPointF(0, 0), 1.0, Qt::NoModifier);
        QCOMPARE(wanted.count(), 0);
        editor.release();
        QCOMPARE(wanted.count(), 1);
        click(editor, QPointF(0, 0));
        QCOMPARE(wanted.count(), 1);
    }

    void selectsForMenu()
    {
        MapEditor editor;
        editor.open(sampleMap());
        editor.selectForMenu(QPointF(200, 0), 1.0);
        QCOMPARE(editor.selection().links, QSet<int>{0});
        editor.selectForMenu(QPointF(100, 500), 1.0); // inside the area
        QCOMPARE(editor.selection().areas, QSet<int>{0});
        drag(editor, QPointF(-100, -100), QPointF(500, 100));
        editor.selectForMenu(QPointF(0, 0), 1.0); // one of the two selected
        QCOMPARE(editor.selection().nodes, (QSet<int>{1, 2}));
        editor.selectForMenu(QPointF(800, 0), 1.0); // another one
        QCOMPARE(editor.selection().nodes, QSet<int>{3});

        editor.selectForMenu(QPointF(-503, -500), 1.0); // nothing there
        QVERIFY(editor.selection().isEmpty());
        editor.addNodeAtMenu();
        QCOMPARE(editor.map().nodes.last().position, QPointF(-500, -500));
        QCOMPARE(editor.selection().nodes, QSet<int>{editor.map().nodes.last().id});
    }
};

QTEST_MAIN(TestMapEditor)
#include "test_mapeditor.moc"
