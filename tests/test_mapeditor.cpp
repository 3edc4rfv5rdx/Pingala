#include "mapeditor.h"
#include "propertiespanel.h"

#include <QLineEdit>
#include <QSignalSpy>
#include <QtTest>

using namespace netmon;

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

    void enlargesItems()
    {
        MapEditor editor;
        editor.open(sampleMap());
        const QPointF beside(60, 0); // outside a node of the usual size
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
        editor.setTool(MapEditor::Tool::Link);
        drag(editor, QPointF(400, 0), QPointF(0, 0)); // a ring
        drag(editor, QPointF(400, 0), QPointF(600, 300)); // to nowhere
        QCOMPARE(editor.map().links.size(), 1);
        drag(editor, QPointF(400, 0), QPointF(800, 0));
        QCOMPARE(editor.map().links.size(), 2);
        QCOMPARE(editor.map().links.at(1).to, 3);
        QCOMPARE(editor.selection().links, QSet<int>{1});
    }

    void addsNodesAndAreas()
    {
        MapEditor editor;
        editor.open(NetworkMap());
        QSignalSpy wanted(&editor, &MapEditor::propertiesWanted);
        editor.setTool(MapEditor::Tool::Node);
        click(editor, QPointF(47, -12));
        QCOMPARE(editor.map().nodes.size(), 1);
        QCOMPARE(editor.map().nodes.at(0).position, QPointF(40, -20));
        QCOMPARE(editor.map().root, editor.map().nodes.at(0).id);
        QCOMPARE(wanted.count(), 1);
        QVERIFY(editor.tool() == MapEditor::Tool::Select);

        editor.setTool(MapEditor::Tool::Area);
        drag(editor, QPointF(500, 500), QPointF(301, 398));
        QCOMPARE(editor.map().areas.at(0).rect, QRectF(300, 400, 200, 100));
        // By the handle in its corner.
        drag(editor, QPointF(500, 500), QPointF(560, 540));
        QCOMPARE(editor.map().areas.at(0).rect, QRectF(300, 400, 260, 140));

        // By its sides, not past each other.
        drag(editor, QPointF(300, 450), QPointF(260, 470));
        QCOMPARE(editor.map().areas.at(0).rect, QRectF(260, 400, 300, 140));
        drag(editor, QPointF(450, 400), QPointF(450, 900));
        QCOMPARE(editor.map().areas.at(0).rect, QRectF(260, 520, 300, 20));
        editor.undo();
        // The inside moves it while it is selected; a click there lets it go.
        drag(editor, QPointF(400, 480), QPointF(440, 460));
        QCOMPARE(editor.map().areas.at(0).rect, QRectF(300, 380, 300, 140));
        click(editor, QPointF(440, 460));
        QVERIFY(editor.selection().isEmpty());
        // The frame resizes it at once, selected or not.
        drag(editor, QPointF(600, 450), QPointF(640, 450));
        QCOMPARE(editor.map().areas.at(0).rect, QRectF(300, 380, 340, 140));

        editor.removeSelected();
        QVERIFY(editor.map().areas.isEmpty());
        editor.undo();
        QCOMPARE(editor.selection().areas, QSet<int>{0});
    }

    void changesProperties()
    {
        MapEditor editor;
        PropertiesPanel panel(&editor);
        editor.open(sampleMap());
        click(editor, QPointF(400, 0));
        QLineEdit *name = nullptr;
        const QList<QLineEdit *> fields = panel.findChildren<QLineEdit *>();
        for (QLineEdit *field : fields) {
            if (field->text() == QStringLiteral("N2"))
                name = field;
        }
        QVERIFY(name);
        panel.apply();
        QVERIFY(editor.undoStack().isClean()); // nothing typed
        name->setText(QStringLiteral(" Core "));
        panel.apply();
        QCOMPARE(editor.map().nodes.at(1).name, QStringLiteral("Core"));
        name->setText(QString());
        panel.apply();
        QCOMPARE(name->text(), QStringLiteral("Core"));
        QCOMPARE(editor.undoStack().count(), 1);
        editor.undo();
        QCOMPARE(name->text(), QStringLiteral("N2"));

        QLineEdit *interval = nullptr;
        for (QLineEdit *field : fields) {
            if (field->placeholderText() == QStringLiteral("2"))
                interval = field;
        }
        QVERIFY(interval);
        interval->setText(QStringLiteral("2,5"));
        panel.apply();
        QCOMPARE(editor.map().nodes.at(1).limits.intervalMs, 2500);
        interval->setText(QStringLiteral("0.1")); // too quick
        panel.apply();
        QCOMPARE(interval->text(), QStringLiteral("2.5"));
        interval->clear();
        panel.apply();
        QCOMPARE(editor.map().nodes.at(1).limits.intervalMs, COMMON_LIMIT);

        MapNode node = editor.map().nodes.at(1);
        editor.changeNode(node, true);
        QCOMPARE(editor.map().root, 2);
    }
};

QTEST_MAIN(TestMapEditor)
#include "test_mapeditor.moc"
