#include "alarms.h"
#include "alarmsound.h"
#include "appsettings.h"
#include "dialogs.h"
#include "fakepinger.h"
#include "historydialog.h"
#include "jsonio.h"
#include "language.h"
#include "mainwindow.h"
#include "mapeditor.h"
#include "mapitems.h"
#include "mapscene.h"
#include "mapview.h"
#include "nodeicons.h"
#include "pictureshift.h"
#include "screenkeeper.h"
#include "screensaver.h"
#include "settingsdialog.h"
#include "statusline.h"
#include "statetext.h"
#include "theme.h"
#include "toggleswitch.h"

#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QDateEdit>
#include <QDir>
#include <QFile>
#include <QGraphicsScene>
#include <QImage>
#include <QInputDialog>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QRegularExpression>
#include <QScrollBar>
#include <QSignalSpy>
#include <QSlider>
#include <QTabWidget>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTimeEdit>
#include <QTimer>
#include <QTranslator>
#include <QtTest>

#include <algorithm>
#include <cmath>
#include <utility>

using namespace pingala;

namespace {

const QList<NodeKind> ALL_KINDS = {
    NodeKind::Router, NodeKind::WifiRouter, NodeKind::Switch,   NodeKind::AccessPoint,
    NodeKind::Server, NodeKind::Tv,         NodeKind::Internet, NodeKind::Other,
    NodeKind::Uplink, NodeKind::Computer, NodeKind::Hypervisor, NodeKind::VirtualMachine,
    NodeKind::Backup, NodeKind::Nas, NodeKind::Ilo, NodeKind::Interface,
};

MapNode node(int id, NodeKind kind, const QPointF &position)
{
    MapNode result;
    result.id = id;
    result.name = QStringLiteral("N%1").arg(id);
    result.host = QStringLiteral("10.0.0.%1").arg(id);
    result.kind = kind;
    result.position = position;
    return result;
}

NetworkMap sampleMap()
{
    NetworkMap map;
    map.root = 1;
    map.nodes = {node(1, NodeKind::Router, QPointF(0, 0)),
                 node(2, NodeKind::Switch, QPointF(400, 0))};
    // Written from the far end.
    map.links = {MapLink{2, 1, QString()}};
    return map;
}

// A main map whose node 2 is the pill of a branch, that has its way back at 1,
// with nothing to ping; returns the path of the main one.
QString writeBranchedMaps(const QTemporaryDir &folder)
{
    NetworkMap main = sampleMap();
    for (MapNode &node : main.nodes)
        node.host.clear();
    NetworkMap branch = main;
    main.isMain = true;
    main.nodes[1].branch = 5;
    branch.nodes[0].kind = NodeKind::Uplink;
    const QString path = folder.filePath(QStringLiteral("Main.json"));
    QString error;
    const bool written =
        MapFile::write(path, main, error)
        && MapFile::write(folder.filePath(QStringLiteral("5.Branch.json")), branch, error);
    return written ? path : QString();
}

// The scene around 'center', one pixel to a map unit.
QImage picture(QGraphicsScene &scene, const QPointF &center, int size)
{
    QImage image(size, size, QImage::Format_RGB32);
    QPainter painter(&image);
    scene.render(&painter, QRectF(image.rect()),
                 QRectF(center.x() - size / 2.0, center.y() - size / 2.0, size, size));
    return image;
}

int pixelsOf(const QImage &image, const QColor &color)
{
    int count = 0;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            if (image.pixelColor(x, y) == color)
                ++count;
        }
    }
    return count;
}

} // namespace

class TestMapView : public QObject
{
    Q_OBJECT

private slots:
    void linksGoingByAreasAreTold()
    {
        NetworkMap map;
        MapNode a;
        a.id = 1;
        a.position = QPointF(-500, 0);
        MapNode b = a;
        b.id = 2;
        b.position = QPointF(500, 0);
        MapNode c = a;
        c.id = 3;
        c.position = QPointF(0, 10);
        map.nodes = {a, b, c};
        MapArea middle;
        middle.rect = QRectF(-100, -100, 200, 200);
        MapArea aside;
        aside.rect = QRectF(-100, 300, 200, 200);
        map.areas = {middle, aside};
        MapLink across;
        across.from = 1;
        across.to = 2;
        MapLink into = across;
        into.to = 3;
        // Through the middle with no end in it; the area aside is not touched.
        QCOMPARE(passedAreas(map, across, {a.position, b.position}),
                 QList<QRectF>{middle.rect});
        // Into the middle: it is a link of that area.
        QVERIFY(passedAreas(map, into, {a.position, c.position}).isEmpty());
        // A link too short to be seen.
        QVERIFY(passedAreas(map, across, {}).isEmpty());
        // Led round the middle, through the area aside.
        const QList<QPointF> round = {a.position, QPointF(-500, 400), QPointF(500, 400),
                                      b.position};
        QCOMPARE(passedAreas(map, across, round), QList<QRectF>{aside.rect});
    }

    void linksOpenTheFramesTheyCross()
    {
        const QRectF frame(0, 0, 100, 50);
        // In at the left, out at the right.
        QCOMPARE(frameCrossings(frame, QLineF(-10, 20, 110, 20)),
                 (QList<QPointF>{QPointF(100, 20), QPointF(0, 20)}));
        // From inside out through the top.
        QCOMPARE(frameCrossings(frame, QLineF(50, 25, 50, -25)), QList<QPointF>{QPointF(50, 0)});
        // All inside, and all outside.
        QVERIFY(frameCrossings(frame, QLineF(10, 10, 90, 40)).isEmpty());
        QVERIFY(frameCrossings(frame, QLineF(-10, -10, -10, 60)).isEmpty());
        // Through a corner: one opening, not two.
        QCOMPARE(frameCrossings(frame, QLineF(-10, -10, 10, 10)), QList<QPointF>{QPointF(0, 0)});
    }

    void initTestCase()
    {
        // Settings written here never reach the user's own.
        QVERIFY(m_home.isValid());
        qputenv("HOME", QFile::encodeName(m_home.path()));
        qputenv("USERPROFILE", QFile::encodeName(m_home.path()));
        QVERIFY(AppSettings::confirmQuit()); // the usual one
        AppSettings::setConfirmQuit(false); // no question is to stop a test
    }

    void drawsEveryKindAndState()
    {
        const int size = 100;
        for (NodeKind kind : ALL_KINDS) {
            for (NodeState state : {NodeState::Unknown, NodeState::NotChecked, NodeState::Up,
                                    NodeState::Degraded, NodeState::Down, NodeState::LikelyDown,
                                    NodeState::Unreachable}) {
                NetworkMap map;
                map.root = 1;
                map.nodes = {node(1, kind, QPointF(0, 0))};
                MapScene scene;
                scene.setMap(map);
                scene.setNodeState(1, state);
                const QImage image = picture(scene, QPointF(0, 0), size);
                const StateStyle style = stateStyle(state);
                QVERIFY(pixelsOf(image, style.color) > 0);
                // Black is not the background: it is only on a square and
                // around a question mark.
                QCOMPARE(pixelsOf(image, QColor(Qt::black)) > 0,
                         style.filled || style.questionMark);
                // A large one, not a few dots.
                QCOMPARE(pixelsOf(image, color::QUESTION) > 200, style.questionMark);
            }
        }
    }

    void maintenanceIsNoAlarm()
    {
        NetworkMap map;
        map.root = 1;
        map.nodes = {node(1, NodeKind::Switch, QPointF(0, 0))};
        map.nodes[0].name.clear(); // it is white too
        MapScene scene;
        const QColor red = stateStyle(NodeState::Down).color;
        const auto paint = [&](bool maintenance) {
            map.nodes[0].maintenance = maintenance;
            scene.setMap(map);
            scene.setNodeState(1, NodeState::Down);
            return picture(scene, QPointF(0, 0), 100);
        };
        const QImage alarm = paint(false);
        const QImage calm = paint(true);
        // Red lines in place of a red square, and a wrench.
        QVERIFY(pixelsOf(calm, red) > 0);
        QVERIFY(pixelsOf(calm, red) < pixelsOf(alarm, red) / 2);
        QCOMPARE(pixelsOf(alarm, color::TEXT), 0);
        QVERIFY(pixelsOf(calm, color::TEXT) > 100);
    }

    void noAlarmIsBlueAndYellowWhenDown()
    {
        const QColor blue = stateStyle(NodeState::Unreachable).color;
        for (NodeState state : {NodeState::Up, NodeState::Degraded})
            QCOMPARE(stateStyle(state, false, true).color, blue);
        for (NodeState state : {NodeState::Down, NodeState::LikelyDown}) {
            const StateStyle style = stateStyle(state, false, true);
            QCOMPARE(style.color, color::QUESTION);
            QVERIFY(!style.filled);
        }
    }

    void roundTheClockNameHasItsColour()
    {
        NetworkMap map = sampleMap();
        map.nodes[0].name = QStringLiteral("HHHH");
        MapScene scene;
        scene.setMap(map);
        const QRectF all = scene.contentRect();
        const auto inked = [&] {
            return pixelsOf(picture(scene, QPointF(0, all.center().y()), 300),
                            color::ROUND_THE_CLOCK);
        };
        QCOMPARE(inked(), 0);
        map.nodes[0].roundTheClock = true;
        scene.setMap(map);
        QVERIFY(inked() > 0);
    }

    void alarmFlashesUntilAcknowledged()
    {
        NetworkMap map = sampleMap();
        QHash<int, NodeState> states = {{1, NodeState::Up}, {2, NodeState::Up}};
        Alarms alarms;
        AlarmConfig config;
        config.sound = false; // not to be heard while building
        alarms.setConfig(config);
        QSignalSpy background(&alarms, &Alarms::backgroundChanged);
        QSignalSpy blinks(&alarms, &Alarms::blinked);
        const auto brightest = [&background] {
            QColor best = Qt::transparent;
            for (const QList<QVariant> &call : std::as_const(background)) {
                const QColor color = call.first().value<QColor>();
                if (color.alpha() > best.alpha())
                    best = color;
            }
            return best;
        };
        alarms.update(map, states, true);
        QVERIFY(!alarms.isPending());
        QVERIFY(!alarms.frameColor().isValid());

        states.insert(2, NodeState::Down);
        alarms.update(map, states, true);
        QVERIFY(alarms.isPending());
        QCOMPARE(alarms.frameColor(), color::FALL_FRAME);
        QTRY_VERIFY(brightest().alpha() > 150);
        QCOMPARE(brightest().red(), color::FALL_FLASH.red());
        QTRY_VERIFY(std::any_of(blinks.cbegin(), blinks.cend(), [](const QList<QVariant> &call) {
            return call.first().toBool();
        }));

        alarms.acknowledge();
        QVERIFY(!alarms.isPending());
        QVERIFY(!alarms.frameColor().isValid());
        QCOMPARE(background.last().first().value<QColor>().alpha(), 0);
        QVERIFY(!blinks.last().first().toBool());
        background.clear();
        QTest::qWait(700);
        QCOMPARE(brightest().alpha(), 0);

        // With no flashes the alarm is still there to be acknowledged.
        config.flash = false;
        alarms.setConfig(config);
        states.insert(1, NodeState::Down);
        alarms.update(map, states, true);
        QVERIFY(alarms.isPending());
        QVERIFY(!alarms.frameColor().isValid());
        QTest::qWait(700);
        QCOMPARE(brightest().alpha(), 0);
    }

    void soundTellsWhatIsWrong()
    {
        // Nothing is played here: only what is told of the settings.
        AlarmSound sound;
        AlarmConfig config;
        config.sound = false;
        config.soundDevice = QStringLiteral("no-such-output");
        sound.setConfig(config);
        QVERIFY(sound.error().isEmpty()); // no matter while sound is off
        QSignalSpy changed(&sound, &AlarmSound::errorChanged);
        config.sound = true;
        sound.setConfig(config);
        QVERIFY(sound.error().contains(QStringLiteral("no-such-output")));
        QCOMPARE(changed.count(), 1);
        config.soundDevice.clear(); // the system's output is always there
        sound.setConfig(config);
        QVERIFY(!sound.error().contains(QStringLiteral("no-such-output")));

        config.fallSound = QDir::temp().filePath(QStringLiteral("absent.wav"));
        sound.setConfig(config);
        QTRY_VERIFY(sound.error().contains(QStringLiteral("absent.wav")));
        config.sound = false;
        sound.setConfig(config);
        QVERIFY(sound.error().isEmpty());
    }

    void showsHistory()
    {
        QTemporaryDir folder;
        const QDateTime now = QDateTime::currentDateTime().addSecs(-600);
        const auto add = [&folder](const QDateTime &time, const char *node, NodeState from,
                                   NodeState to, const char *host = "") {
            HistoryEvent event;
            event.time = time;
            event.map = QStringLiteral("Main");
            event.node = QLatin1String(node);
            event.host = QLatin1String(host);
            event.from = from;
            event.to = to;
            event.lastedSeconds = 5;
            QString error;
            QVERIFY2(HistoryFiles::append(folder.path(), event, error), qPrintable(error));
        };
        HistoryEvent started;
        started.time = now;
        started.kind = HistoryEvent::Kind::Started;
        QString error;
        QVERIFY(HistoryFiles::append(folder.path(), started, error));
        add(now.addSecs(10), "SW", NodeState::Up, NodeState::Down);
        add(now.addSecs(20), "AP", NodeState::Up, NodeState::Degraded);
        add(now.addSecs(70), "SW", NodeState::Down, NodeState::Up);

        HistoryDialog dialog(folder.path());
        const QList<QTableWidget *> tables = dialog.findChildren<QTableWidget *>();
        QCOMPARE(tables.size(), 2);
        // Their order among the children is the splitter's: told by columns.
        const bool summariesFirst = tables.at(0)->columnCount() < tables.at(1)->columnCount();
        QTableWidget *summaries = tables.at(summariesFirst ? 0 : 1);
        QTableWidget *events = tables.at(summariesFirst ? 1 : 0);
        QCOMPARE(summaries->rowCount(), 1); // only SW went down
        QCOMPARE(summaries->item(0, 1)->text(), QStringLiteral("SW"));
        QCOMPARE(summaries->item(0, 3)->text(), QStringLiteral("1"));
        QCOMPARE(events->rowCount(), 4);
        QCOMPARE(events->item(0, 2)->text(), QStringLiteral("SW")); // the newest first

        // Its events, and the start of the program.
        emit summaries->cellClicked(0, 0);
        QCOMPARE(events->rowCount(), 3);
        QComboBox *node = dialog.findChild<QComboBox *>();
        node->setCurrentIndex(0); // all of them
        QCOMPARE(events->rowCount(), 4);

        // Two of one name: a line for each, told apart by the address.
        add(now.addSecs(100), "WAN", NodeState::Up, NodeState::Down, "10.0.0.1");
        add(now.addSecs(100), "WAN", NodeState::Up, NodeState::Down, "10.0.0.2");
        add(now.addSecs(110), "WAN", NodeState::Down, NodeState::Up, "10.0.0.1");
        HistoryDialog again(folder.path());
        node = again.findChild<QComboBox *>();
        const int first = node->findText(QStringLiteral("Main: WAN (10.0.0.1)"));
        QVERIFY(first > 0);
        QVERIFY(node->findText(QStringLiteral("Main: WAN (10.0.0.2)")) > 0);
        QVERIFY(node->findText(QStringLiteral("Main: SW")) > 0);
        node->setCurrentIndex(first);
        const QList<QTableWidget *> tablesAgain = again.findChildren<QTableWidget *>();
        QTableWidget *eventsAgain = tablesAgain.at(summariesFirst ? 1 : 0);
        QCOMPARE(eventsAgain->rowCount(), 3); // its two and the start
    }

    void historyOpensForNodeWithNothingKept()
    {
        QTemporaryDir folder;
        const HistoryPlace place{QStringLiteral("Main"), QStringLiteral("SW"), QString()};
        HistoryDialog dialog(folder.path(), nullptr, place);
        QCOMPARE(dialog.findChild<QComboBox *>()->currentText(), QStringLiteral("Main: SW"));
    }

    void historyListsNodeDownAllPeriod()
    {
        QTemporaryDir folder;
        HistoryEvent event;
        event.time = QDateTime::currentDateTime().addDays(-2);
        event.map = QStringLiteral("Main");
        event.node = QStringLiteral("SW");
        event.from = NodeState::Up;
        event.to = NodeState::Down;
        QString error;
        QVERIFY2(HistoryFiles::append(folder.path(), event, error), qPrintable(error));
        HistoryDialog dialog(folder.path());
        const QDate today = QDate::currentDate();
        const QList<QDateEdit *> dates = dialog.findChildren<QDateEdit *>();
        for (QDateEdit *date : dates)
            date->setDate(today);
        QTableWidget *summaries = nullptr;
        QTableWidget *events = nullptr;
        const QList<QTableWidget *> tables = dialog.findChildren<QTableWidget *>();
        for (QTableWidget *table : tables)
            (table->columnCount() == 5 ? summaries : events) = table;
        QVERIFY(summaries && events);
        QCOMPARE(events->rowCount(), 0); // none today
        QCOMPARE(summaries->rowCount(), 1);
        QCOMPARE(summaries->item(0, 3)->text(), QStringLiteral("0"));
        emit summaries->cellClicked(0, 0);
        QCOMPARE(dialog.findChild<QComboBox *>()->currentText(), QStringLiteral("Main: SW"));
    }

    void statusCountsNodes()
    {
        StatusLine status;
        const QRegularExpression onlyClock(QStringLiteral("^\\d\\d:\\d\\d:\\d\\d$"));
        QVERIFY(onlyClock.match(status.text()).hasMatch());
        NetworkMap map = sampleMap();
        map.nodes.append(node(3, NodeKind::Server, QPointF(800, 0)));
        map.nodes.append(node(4, NodeKind::Server, QPointF(800, 100)));
        map.nodes.append(node(5, NodeKind::Server, QPointF(800, 200)));
        map.nodes[3].maintenance = true;
        const StateCounts counts = countStates(map, {{1, NodeState::Up},
                                                     {2, NodeState::LikelyDown},
                                                     {3, NodeState::Unreachable},
                                                     {4, NodeState::Down},
                                                     {5, NodeState::Up}});
        QCOMPARE(counts.up, 2);
        QCOMPARE(counts.degraded, 0);
        QCOMPARE(counts.down, 1);
        status.setCounts(counts);
        QVERIFY(status.text().contains(QStringLiteral("Up 2")));
        QVERIFY(!status.text().contains(QStringLiteral("Poor")));
        QVERIFY(status.text().contains(QStringLiteral("Down 1")));
        // The clock goes by itself.
        const QString before = status.text();
        QTRY_VERIFY(status.text() != before);
    }

    void blinkingNodeIsDimInTurn()
    {
        MapScene scene;
        scene.setMap(sampleMap());
        scene.setNodeState(1, NodeState::Down);
        scene.setNodeState(2, NodeState::Down);
        scene.setBlinking({1});
        const QColor red = stateStyle(NodeState::Down).color;
        const auto isBright = [&](double x) {
            return pixelsOf(picture(scene, QPointF(x, 0), 80), red) > 500;
        };
        QVERIFY(isBright(0) && isBright(400));
        scene.setDim(true);
        QVERIFY(!isBright(0));
        QVERIFY(isBright(400));
        scene.setMap(sampleMap()); // drawn anew in the midst of it
        scene.setNodeState(1, NodeState::Down);
        QVERIFY(!isBright(0));
        scene.setDim(false);
        QVERIFY(isBright(0));
    }

    void partsStandRightUnderDrawings()
    {
        for (NodeKind kind : ALL_KINDS)
            QVERIFY(std::abs(nodeIcon(kind).boundingRect().bottom() - drawingBottom(kind)) < 0.5);
    }

    void iconsFitTheirCircle()
    {
        for (NodeKind kind : ALL_KINDS) {
            const QList<QPolygonF> lines = nodeIcon(kind).toSubpathPolygons();
            QVERIFY(!lines.isEmpty());
            for (const QPolygonF &line : lines) {
                for (const QPointF &point : line)
                    QVERIFY(QLineF(QPointF(0, 0), point).length() <= ICON_RADIUS);
            }
        }
    }

    void prefersFilesBesideProgram()
    {
        const QString home = QDir::home().filePath(QStringLiteral(".Pingala"));
        QTemporaryDir withMaps;
        QCOMPARE(AppSettings::dataFolderFor(withMaps.path()), home);
        QVERIFY(QDir(withMaps.path()).mkdir(QStringLiteral("maps")));
        QCOMPARE(AppSettings::dataFolderFor(withMaps.path()), withMaps.path());

        QTemporaryDir withSettings;
        QFile file(withSettings.filePath(QStringLiteral("settings.ini")));
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(AppSettings::dataFolderFor(withSettings.path()), withSettings.path());
    }

    void remembersMapByPlace()
    {
        const QString inside =
            QDir(AppSettings::mapsFolder()).filePath(QStringLiteral("x.json"));
        AppSettings::setCurrentMap(inside);
        QCOMPARE(AppSettings::currentMap(), inside);
        QFile file(QDir(AppSettings::dataFolder()).filePath(QStringLiteral("settings.ini")));
        QVERIFY(file.open(QIODevice::ReadOnly));
        QVERIFY(file.readAll().contains("current=maps/x.json"));

        const QString outside = QDir::temp().filePath(QStringLiteral("y.json"));
        AppSettings::setCurrentMap(outside);
        QCOMPARE(AppSettings::currentMap(), outside);
        AppSettings::setCurrentMap(QString());
        QVERIFY(AppSettings::currentMap().isEmpty());
    }

    void writesUsualSettings()
    {
        AppSettings::monitorConfig();
        QFile file(QDir(AppSettings::dataFolder()).filePath(QStringLiteral("settings.ini")));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QByteArray text = file.readAll();
        QVERIFY(text.contains("intervalSeconds=10\n"));
        QVERIFY(text.contains("slowMs=100\n"));
        QCOMPARE(AppSettings::monitorConfig().graceMs, 30000);
    }

    void tellsOfSettingsNotWritten()
    {
        AppSettings::setConfirmQuit(false);
        QVERIFY(!AppSettings::cannotWrite());
        const QString path = AppSettings::settingsFile();
        QVERIFY(QFile::setPermissions(path, QFile::ReadOwner));
        if (QFile(path).open(QIODevice::ReadWrite))
            QSKIP("This user may write anything");
        MainWindow window;
        window.openMap(QStringLiteral("/nowhere.json"));
        window.show();
        const auto tells = [&window, &path] {
            const QList<QLabel *> labels = window.findChildren<QLabel *>();
            return std::any_of(labels.cbegin(), labels.cend(), [&path](const QLabel *label) {
                return label->text().contains(path);
            });
        };
        AppSettings::setConfirmQuit(false);
        QVERIFY(AppSettings::cannotWrite());
        QTRY_VERIFY(tells());
        QVERIFY(QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner));
        AppSettings::setConfirmQuit(false);
        QVERIFY(!AppSettings::cannotWrite());
        QTRY_VERIFY(!tells());
        QVERIFY(window.close());
    }

    void readsSecondsFromFile()
    {
        const QString path =
            QDir(AppSettings::dataFolder()).filePath(QStringLiteral("settings.ini"));
        QVERIFY(QDir().mkpath(AppSettings::dataFolder()));
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("[ping]\nintervalSeconds=2.5\ntimeoutSeconds=0,5\nslowMs=fast\n");
        file.close();
        const MonitorConfig config = AppSettings::monitorConfig();
        QCOMPARE(config.intervalMs, 2500);
        QCOMPARE(config.timeoutMs, 500);
        QCOMPARE(config.slowMs, MonitorConfig().slowMs);
    }

    void thinsLinksThatAreUp()
    {
        NetworkMap map;
        for (int i = 0; i < 2; ++i) {
            MapNode node;
            node.position = QPointF(i * 400, 0);
            addNode(map, node);
        }
        map.links = {MapLink{1, 2, QString()}};
        MapScene scene;
        // How many pixels wide the link is in the middle.
        const auto width = [&scene] {
            QImage image(20, 20, QImage::Format_RGB32);
            image.fill(color::BACKGROUND);
            QPainter painter(&image);
            scene.render(&painter, QRectF(image.rect()), QRectF(190, -10, 20, 20));
            painter.end();
            int count = 0;
            for (int y = 0; y < image.height(); ++y)
                count += image.pixelColor(10, y) != color::BACKGROUND;
            return count;
        };
        scene.setMap(map);
        scene.setNodeState(2, NodeState::Up);
        const int thin = width();
        QVERIFY(thin > 0);
        scene.setThinLinks(false);
        const int usual = width();
        QVERIFY(usual > thin);
        scene.setMap(map); // the next map too
        scene.setNodeState(2, NodeState::Up);
        QCOMPARE(width(), usual);
        scene.setThinLinks(true);
        QCOMPARE(width(), thin);
        scene.setNodeState(2, NodeState::Unreachable);
        QCOMPARE(width(), usual);
    }

    void changesSettings()
    {
        MonitorConfig before;
        before.graceMs = 45000;
        SettingsDialog dialog(before, AlarmConfig(), ScreenSchedule(), QStringLiteral("uk"),
                              false, true, false, false, false, false, QString(), WebConfig());
        QVERIFY(!dialog.confirmQuit());
        QVERIFY(!dialog.thinLinks());
        QVERIFY(!dialog.oneCopy());
        QVERIFY(dialog.pingPaused());
        QCOMPARE(dialog.language(), QStringLiteral("uk"));
        // In the order of the dialog: interval, timeout, misses and so on. A
        // page added is put first among the children, so they go page by page.
        QTabWidget *pages = dialog.findChild<QTabWidget *>();
        QVERIFY(pages);
        QList<QLineEdit *> fields;
        for (int i = 0; i < pages->count(); ++i)
            fields += pages->widget(i)->findChildren<QLineEdit *>();
        QCOMPARE(fields.size(), 19); // two of them belong to the hours
        QCOMPARE(fields.at(0)->text(), QStringLiteral("10"));
        QCOMPARE(fields.at(7)->text(), QStringLiteral("45"));
        fields.at(0)->setText(QStringLiteral("0,5"));
        dialog.accept(); // the timeout is longer than the interval
        QVERIFY(dialog.result() != QDialog::Accepted);
        QCOMPARE(dialog.config().intervalMs, before.intervalMs);
        fields.at(1)->setText(QStringLiteral("0.4"));
        fields.at(2)->setText(QStringLiteral("1"));
        dialog.accept(); // one miss alone is never a failure
        QVERIFY(dialog.result() != QDialog::Accepted);
        fields.at(2)->clear(); // the usual one
        fields.at(8)->setText(QStringLiteral("5"));
        dialog.accept(); // too often: its page is shown
        QVERIFY(dialog.result() != QDialog::Accepted);
        QCOMPARE(pages->currentWidget()->isAncestorOf(fields.at(8)), true);
        fields.at(8)->setText(QStringLiteral("90"));
        pages->widget(2)->findChild<QCheckBox *>()->setChecked(false); // the flashes
        fields.at(9)->setText(QStringLiteral(" down.wav "));
        QSlider *volume = pages->widget(2)->findChild<QSlider *>();
        QVERIFY(volume);
        QCOMPARE(volume->value(), 100);
        volume->setValue(40);
        fields.at(14)->setText(QStringLiteral("3"));
        QCOMPARE(fields.at(17)->text(), QStringLiteral("/etc/SendTelega.sh"));
        fields.at(17)->clear(); // no messages
        fields.at(18)->setText(QStringLiteral("10.0.0"));
        dialog.accept(); // no address of a syslog server
        QVERIFY(dialog.result() != QDialog::Accepted);
        fields.at(18)->setText(QStringLiteral(" log.lan:1514 "));
        QCOMPARE(dialog.syslogServer(), QStringLiteral("log.lan:1514"));
        const QList<QTimeEdit *> hours = dialog.findChildren<QTimeEdit *>();
        QCOMPARE(hours.size(), 2);
        hours.at(0)->setTime(QTime(18, 0));
        dialog.accept(); // the end is before it
        QVERIFY(dialog.result() != QDialog::Accepted);
        hours.at(1)->setTime(QTime(19, 5));
        dialog.accept();
        QCOMPARE(dialog.result(), int(QDialog::Accepted));

        AppSettings::setMonitorConfig(dialog.config());
        const MonitorConfig saved = AppSettings::monitorConfig();
        QCOMPARE(saved.intervalMs, 500);
        QCOMPARE(saved.timeoutMs, 400);
        QCOMPARE(saved.downAfter, MonitorConfig().downAfter);
        QCOMPARE(saved.graceMs, 45000);
        AppSettings::setMonitorConfig(MonitorConfig());
        QVERIFY(AppSettings::alarmConfig().flash); // the usual one, written down
        AppSettings::setAlarmConfig(dialog.alarms());
        QCOMPARE(AppSettings::alarmConfig().repeatSeconds, 90);
        QVERIFY(!AppSettings::alarmConfig().flash);
        QVERIFY(AppSettings::alarmConfig().sound);
        QCOMPARE(AppSettings::alarmConfig().volumePercent, 40);
        QVERIFY(AppSettings::alarmConfig().soundDevice.isEmpty()); // the system's
        QCOMPARE(AppSettings::alarmConfig().fallSound, QStringLiteral("down.wav"));
        QVERIFY(AppSettings::alarmConfig().riseSound.isEmpty()); // the built-in one
        AppSettings::setAlarmConfig(AlarmConfig());

        QCOMPARE(AppSettings::screenSchedule().from, QTime(7, 30));
        ScreenSchedule schedule = dialog.schedule();
        QCOMPARE(schedule.workDays, ScreenSchedule().workDays);
        QVERIFY(schedule.onlyRoundTheClock);
        schedule.onlyRoundTheClock = false;
        QVERIFY(!schedule.alwaysWork);
        schedule.alwaysWork = true;
        QVERIFY(!schedule.notifyAtWork);
        schedule.notifyAtWork = true;
        schedule.workDays = {6, 7};
        AppSettings::setScreenSchedule(schedule);
        QCOMPARE(AppSettings::screenSchedule().from, QTime(18, 0));
        QCOMPARE(AppSettings::screenSchedule().to, QTime(19, 5));
        QCOMPARE(AppSettings::screenSchedule().idleMinutes, 3);
        QCOMPARE(AppSettings::screenSchedule().workDays, (QSet<int>{6, 7}));
        QVERIFY(AppSettings::screenSchedule().screensaver);
        QVERIFY(AppSettings::screenSchedule().keepScreenOn);
        QVERIFY(!AppSettings::screenSchedule().onlyRoundTheClock);
        QVERIFY(AppSettings::screenSchedule().alwaysWork);
        QVERIFY(AppSettings::screenSchedule().notifyAtWork);
        QVERIFY(AppSettings::screenSchedule().notifyScript.isEmpty());
        AppSettings::setScreenSchedule(ScreenSchedule());

        // Not known: as the system.
        QVERIFY(SettingsDialog(before, AlarmConfig(), ScreenSchedule(), QStringLiteral("xx"),
                               true, false, true, false, true, true, QString(), WebConfig())
                    .language()
                    .isEmpty());
    }

    void saysDurations()
    {
        QCOMPARE(StateText::duration(40 * 1000), QStringLiteral("40 s"));
        QCOMPARE(StateText::duration(130 * 60 * 1000), QStringLiteral("2 h 10 min"));
        QCOMPARE(StateText::duration(qint64(76) * 3600 * 1000), QStringLiteral("3 d 4 h"));
        QCOMPARE(StateText::milliseconds(0.42), QStringLiteral("0.4 ms"));
        QCOMPARE(StateText::milliseconds(25.3), QStringLiteral("25 ms"));
    }

    void linkTakesStateOfFarEnd()
    {
        MapScene scene;
        scene.setMap(sampleMap());
        const QPointF middle(200, 0);
        const int size = 20;
        scene.setNodeState(1, NodeState::Down);
        QCOMPARE(pixelsOf(picture(scene, middle, size), stateStyle(NodeState::Down).color), 0);
        scene.setNodeState(2, NodeState::Down);
        QVERIFY(pixelsOf(picture(scene, middle, size), stateStyle(NodeState::Down).color) > 0);
        scene.setNodeState(99, NodeState::Up); // not on the map
    }

    void clickShowsNodeInfo()
    {
        MapView view;
        view.resize(800, 600);
        view.setMap(sampleMap());
        view.show();
        const auto click = [&view](const QPointF &position) {
            QTest::mouseClick(view.viewport(), Qt::LeftButton, Qt::NoModifier,
                              view.mapFromScene(position));
        };
        const auto infoText = [&view] {
            const QList<QLabel *> labels = view.viewport()->findChildren<QLabel *>();
            for (const QLabel *label : labels) {
                if (label->isVisible() && label->text().contains(QStringLiteral("10.0.0.")))
                    return label->text();
            }
            return QString();
        };
        QCOMPARE(view.infoNode(), NO_NODE);
        click(QPointF(0, 0));
        QCOMPARE(view.infoNode(), 1);
        QVERIFY(infoText().contains(QStringLiteral("N1")));
        QVERIFY(infoText().contains(QStringLiteral("10.0.0.1")));
        QVERIFY(!view.mapScene()->areAddressesShown()); // not on the map
        click(QPointF(400, 0)); // another node
        QCOMPARE(view.infoNode(), 2);
        QVERIFY(infoText().contains(QStringLiteral("10.0.0.2")));
        click(QPointF(200, 0)); // the link: away
        QCOMPARE(view.infoNode(), NO_NODE);
        QVERIFY(infoText().isEmpty());
        click(QPointF(0, 0));
        QTest::keyClick(&view, Qt::Key_Escape);
        QCOMPARE(view.infoNode(), NO_NODE);
        click(QPointF(0, 0));
        QPushButton *close = view.viewport()->findChild<QPushButton *>();
        QVERIFY(close && close->isVisible());
        QTest::mouseClick(close, Qt::LeftButton);
        QCOMPARE(view.infoNode(), NO_NODE);
        view.setMap(sampleMap());
        QCOMPARE(view.infoNode(), NO_NODE);
    }

    void eachPartIsFoundAtItsPlace()
    {
        NetworkMap map = sampleMap();
        map.links.clear();
        map.nodes[0].kind = NodeKind::Hypervisor;
        map.nodes[1].kind = NodeKind::Ilo;
        map.nodes.append(node(3, NodeKind::Interface, QPointF()));
        map.nodes[1].partOf = map.nodes[2].partOf = 1;
        const double top = drawingBottom(map.nodes.at(0).kind);
        map.nodes[1].position = QPointF(0, top + PART_HALF_HEIGHT);
        map.nodes[2].position = QPointF(0, top + 3 * PART_HALF_HEIGHT);
        // In every order of the nodes, and in every one the scene keeps them.
        for (int i = 0; i < 10; ++i) {
            std::swap(map.nodes[1], map.nodes[2]);
            MapScene scene;
            scene.setMap(map);
            QCOMPARE(scene.nodeAt(QPointF(0, 0)), 1);
            for (const double shift : {-8.0, 0.0, 8.0}) {
                QCOMPARE(scene.nodeAt(QPointF(0, top + PART_HALF_HEIGHT + shift)), 2);
                QCOMPARE(scene.nodeAt(QPointF(0, top + 3 * PART_HALF_HEIGHT + shift)), 3);
            }
            // The name of the whole is under them.
            QCOMPARE(scene.nodeAt(QPointF(0, top + 4 * PART_HALF_HEIGHT + 12)), 1);
        }
    }

    void pillIsDoor()
    {
        NetworkMap map = sampleMap();
        map.nodes[1].branch = 3;
        map.nodes[1].name = QStringLiteral("A rather long branch");
        const QRectF pill = nodeDrawingRect(map.nodes.at(1));
        QVERIFY(pill.width() > 2 * SQUARE_HALF);
        MapView view;
        view.resize(1000, 600);
        view.setMap(map);
        view.show();
        MapScene *scene = view.mapScene();
        scene->setDoors({2});
        QSignalSpy doors(&view, &MapView::doorClicked);
        const auto click = [&view](const QPointF &position) {
            QTest::mouseClick(view.viewport(), Qt::LeftButton, Qt::NoModifier,
                              view.mapFromScene(position));
        };
        // Past the square a node would have, still on the pill.
        click(QPointF(400 + pill.width() / 2 - 5, 0));
        QCOMPARE(doors.count(), 1);
        QCOMPARE(doors.at(0).at(0).toInt(), 2);
        QCOMPARE(view.infoNode(), NO_NODE);
        click(QPointF(0, 0)); // no door
        QCOMPARE(doors.count(), 1);
        QCOMPARE(view.infoNode(), 1);
    }

    void linkReachesEdgeOfPill()
    {
        NetworkMap map = sampleMap();
        map.nodes[1].branch = 3;
        const QRectF pill = nodeDrawingRect(map.nodes.at(1));
        const QPointF center = map.nodes.at(1).position;
        // From the side: to the round end.
        QList<QPointF> visible = visibleLink(map, map.links.at(0));
        QVERIFY(qAbs(visible.first().x() - (center.x() + pill.left())) < 1e-9);
        // At the plain node, a router: just short of its circle.
        QVERIFY(qAbs(visible.last().x() - 35) < 0.5);
        // From above: to the straight side.
        map.nodes[0].position = center + QPointF(0, -300);
        visible = visibleLink(map, map.links.at(0));
        QVERIFY(qAbs(visible.first().y() - (center.y() + pill.top())) < 1e-9);
        QVERIFY(qAbs(visible.first().x() - center.x()) < 1e-9);
        // Larger drawings, longer gaps.
        map.itemPercent = 200;
        visible = visibleLink(map, map.links.at(0));
        QVERIFY(qAbs(visible.first().y() - (center.y() + 2 * pill.top())) < 1e-9);
    }

    void pillGathersButLinkKeepsOwnState()
    {
        NetworkMap map = sampleMap();
        map.nodes[1].branch = 3;
        MapScene scene;
        scene.setMap(map);
        const QColor red = stateStyle(NodeState::Down).color;
        scene.setNodeState(2, NodeState::Up, NodeState::Down, NodeState::Up);
        QVERIFY(pixelsOf(picture(scene, QPointF(400, 0), 40), red) > 0);
        QCOMPARE(pixelsOf(picture(scene, QPointF(200, 0), 20), red), 0);
    }

    void dragsMapWithRightButtonOnly()
    {
        MapView view;
        view.resize(800, 600);
        view.setMap(sampleMap());
        view.show();
        QSignalSpy menu(&view, &MapView::menuWanted);
        const QPoint from(100, 100);
        const QPoint shift(60, 40);
        const auto drag = [&](Qt::MouseButton button, const QPoint &shift) {
            const QPointF place = view.mapToScene(from);
            QTest::mousePress(view.viewport(), button, Qt::NoModifier, from);
            // QTest::mouseMove() tells of no button held.
            QMouseEvent move(QEvent::MouseMove, from + shift, view.mapToGlobal(from + shift),
                             Qt::NoButton, button, Qt::NoModifier);
            QCoreApplication::sendEvent(view.viewport(), &move);
            QTest::mouseRelease(view.viewport(), button, Qt::NoModifier, from + shift);
            return view.mapFromScene(place) - from;
        };
        QCOMPARE(drag(Qt::LeftButton, shift), QPoint(0, 0));
        QVERIFY(view.isFitted());
        // A hand that shakes makes a click.
        QCOMPARE(drag(Qt::RightButton, QPoint(1, 0)), QPoint(0, 0));
        QVERIFY(view.isFitted());
        QCOMPARE(menu.count(), 1);
        menu.clear();
        QCOMPARE(drag(Qt::RightButton, shift), shift);
        QVERIFY(!view.isFitted());
        QCOMPARE(menu.count(), 0);
        QTest::mouseClick(view.viewport(), Qt::RightButton, Qt::NoModifier, from);
        QCOMPARE(menu.count(), 1);

        // A release taken by a menu: the map does not stay in the hand.
        const QPointF place = view.mapToScene(from);
        QTest::mousePress(view.viewport(), Qt::RightButton, Qt::NoModifier, from);
        QMouseEvent move(QEvent::MouseMove, from + shift, view.mapToGlobal(from + shift),
                         Qt::NoButton, Qt::NoButton, Qt::NoModifier);
        QCoreApplication::sendEvent(view.viewport(), &move);
        QCOMPARE(view.mapFromScene(place), from);
        QCOMPARE(view.viewport()->cursor().shape(), Qt::ArrowCursor);

        // The name of the map fits it again.
        view.setTitle(QStringLiteral("Title"));
        QLabel *title = nullptr;
        const QList<QLabel *> labels = view.findChildren<QLabel *>();
        for (QLabel *label : labels) {
            if (label->text() == QStringLiteral("Title"))
                title = label;
        }
        QVERIFY(title);
        QTest::mouseClick(title, Qt::LeftButton);
        QVERIFY(view.isFitted());
    }

    void fitsMapToWindow()
    {
        MapView view;
        view.resize(800, 600);
        view.setMap(sampleMap());
        view.show();
        const auto whole = [&view] {
            return view.mapToScene(view.viewport()->rect()).boundingRect()
                .contains(view.mapScene()->contentRect());
        };
        QVERIFY(whole());
        view.resize(300, 200);
        QTRY_COMPARE(view.viewport()->size(), QSize(300, 200));
        QVERIFY(view.isFitted());
        QVERIFY(whole());

        const QPoint before = view.mapFromScene(QPointF(0, 0));
        const int most = PictureShift::MAX_SHIFT;
        for (const QPoint &shift : {QPoint(most, -most), QPoint(-most, most), QPoint(0, 0)}) {
            view.setShift(shift);
            QCOMPARE(view.mapFromScene(QPointF(0, 0)), before + shift);
            QVERIFY(view.isFitted());
            QVERIFY(whole());
        }
    }

    void linksToWayBackAreArrows()
    {
        NetworkMap map = sampleMap();
        map.nodes[0].kind = NodeKind::Uplink;
        MapScene scene;
        scene.setMap(map);
        scene.setNodeState(2, NodeState::Up);
        const QColor green = stateStyle(NodeState::Up).color;
        const QPointF halfway(200, 0);
        const QList<QPointF> arrow = uplinkArrow(map, map.nodes.at(1));
        const QPointF middle = (arrow.first() + arrow.last()) / 2;
        QCOMPARE(arrow.last().x(), 400.0);
        QVERIFY(arrow.last().y() < arrow.first().y());
        QCOMPARE(pixelsOf(picture(scene, halfway, 20), green), 0);
        QVERIFY(pixelsOf(picture(scene, middle, 10), green) > 0);
        QVERIFY(scene.contentRect().contains(arrow.last()));
        scene.setUplinkLinesShown(true); // the state stays
        QVERIFY(pixelsOf(picture(scene, halfway, 20), green) > 0);
        QCOMPARE(pixelsOf(picture(scene, middle, 10), green), 0);
        scene.setUplinkLinesShown(false);
        QVERIFY(pixelsOf(picture(scene, middle, 10), green) > 0);
    }

    void wayBackStaysInCorner()
    {
        NetworkMap map = sampleMap();
        map.nodes[0].kind = NodeKind::Uplink;
        MapEditor editor;
        editor.open(map);
        MapView view;
        view.setEditor(&editor);
        view.resize(800, 600);
        const QPoint place(10, 60);
        view.setUplinkPlace(place);
        view.setMap(map);
        view.show();
        MapScene *scene = view.mapScene();
        const auto isInPlace = [&](const QPoint &shift) {
            const QPointF position = editor.map().nodes.at(0).position;
            const QPointF corner = view.viewportTransform().map(
                position + scene->uplinkRect().topLeft());
            return (corner - (place + shift)).manhattanLength() < 0.01
                   && scene->nodeBounds(1).contains(position);
        };
        QVERIFY(isInPlace(QPoint()));
        // Nothing of the map is under it.
        const QRectF taken =
            scene->uplinkRect().translated(editor.map().nodes.at(0).position);
        QVERIFY(!taken.intersects(scene->contentRect()));
        scene->setNodeState(2, NodeState::Up);
        view.scale(2, 2);
        view.horizontalScrollBar()->setValue(view.horizontalScrollBar()->value() + 150);
        QVERIFY(isInPlace(QPoint()));
        view.setShift(QPoint(3, -2));
        QVERIFY(isInPlace(QPoint(3, -2)));
        view.fitMap();
        QVERIFY(isInPlace(QPoint(3, -2)));
        QVERIFY(editor.undoStack().isClean());
    }

    void shiftsWithinLimits()
    {
        QPoint shift;
        for (int i = 0; i < 1000; ++i) {
            const QPoint next = PictureShift::nextShift(shift);
            QVERIFY(next != shift);
            QVERIFY(qAbs(next.x()) <= PictureShift::MAX_SHIFT);
            QVERIFY(qAbs(next.y()) <= PictureShift::MAX_SHIFT);
            shift = next;
        }
    }

    void opensMaps()
    {
        const QDir folder(AppSettings::mapsFolder());
        QVERIFY(folder.mkpath(QStringLiteral(".")));
        MainWindow window;
        window.openCurrentMap(); // none yet
        QCOMPARE(window.windowTitle(), QStringLiteral("Pingala"));
        for (const char *name : {"b.json", "a.json"}) {
            QFile file(folder.filePath(QLatin1String(name)));
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write(R"({"type": "pingala-map", "format": 1, "root": 1, "nodes": [
                {"id": 1, "name": "A", "kind": "router", "x": 0, "y": 0}]})");
        }
        window.openCurrentMap(); // the first by name
        QCOMPARE(window.windowTitle(), QStringLiteral("a - Pingala"));
        AppSettings::setCurrentMap(folder.filePath(QStringLiteral("b.json")));
        window.openCurrentMap();
        QCOMPARE(window.windowTitle(), QStringLiteral("b - Pingala"));
    }

    void editsMap()
    {
        const QString path =
            QDir(AppSettings::mapsFolder()).filePath(QStringLiteral("edited.json"));
        QVERIFY(QDir().mkpath(AppSettings::mapsFolder()));
        QString error;
        NetworkMap map = sampleMap();
        for (MapNode &node : map.nodes)
            node.host.clear(); // nothing is pinged here
        QVERIFY2(MapFile::write(path, map, error), qPrintable(error));
        MainWindow window;
        window.openMap(path);
        window.show();
        MapView *view = window.findChild<MapView *>();
        MapEditor *editor = window.findChild<MapEditor *>();
        QVERIFY(view && editor);

        const auto trigger = [&window](const QKeySequence &keys) {
            const QList<QAction *> actions = window.findChildren<QAction *>();
            for (QAction *action : actions) {
                if (action->shortcut() == keys)
                    action->trigger();
            }
        };
        // Locked at first: a click selects nothing.
        QVERIFY(editor->isLocked());
        QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier,
                          view->mapFromScene(QPointF(400, 0)));
        QVERIFY(editor->selection().isEmpty());
        QPushButton *lock = nullptr;
        const QList<QPushButton *> buttons = view->findChildren<QPushButton *>();
        for (QPushButton *button : buttons) {
            if (button->text() == QStringLiteral("Lock"))
                lock = button;
        }
        QVERIFY(lock && !lock->isVisible());
        trigger(QKeySequence(Qt::CTRL | Qt::Key_L));
        QVERIFY(!editor->isLocked());
        // The button in the corner locks it again and goes away.
        QVERIFY(lock->isVisible());
        const auto place = [&] { return QRect(lock->mapTo(view, QPoint()), lock->size()); };
        QTRY_VERIFY(place().center().x() > view->width() / 2);
        QVERIFY(view->rect().contains(place()));
        QTest::mouseClick(lock, Qt::LeftButton);
        QVERIFY(editor->isLocked());
        QVERIFY(!lock->isVisible());
        trigger(QKeySequence(Qt::CTRL | Qt::Key_L));
        QVERIFY(!editor->isLocked());
        QVERIFY(view->mapScene()->areAddressesShown());
        QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier,
                          view->mapFromScene(QPointF(400, 0)));
        QCOMPARE(editor->selection().nodes, QSet<int>{2});
        editor->removeSelected();
        QCOMPARE(view->mapScene()->nodeIds(), QList<int>{1});

        // Saved at once, and so is the undoing.
        const auto savedNodes = [&error](const QString &file) {
            NetworkMap saved;
            return MapFile::read(file, saved, error) ? int(saved.nodes.size()) : -1;
        };
        const QString backup = JsonFile::backupPath(path);
        QCOMPARE(savedNodes(path), 1);
        editor->undo();
        QCOMPARE(savedNodes(path), 2);
        editor->redo();
        QCOMPARE(savedNodes(path), 1);
        QCOMPARE(savedNodes(backup), 2); // as it was opened
        QVERIFY(window.close()); // nothing to ask
        QVERIFY(QFile::remove(path));
        QVERIFY(QFile::remove(backup));
    }

    void goesThroughDoors()
    {
        QTemporaryDir folder;
        NetworkMap main = sampleMap();
        for (MapNode &node : main.nodes)
            node.host.clear(); // nothing is pinged here
        main.isMain = true;
        main.nodes[1].branch = 5;
        NetworkMap branch = sampleMap();
        for (MapNode &node : branch.nodes)
            node.host.clear();
        branch.nodes[0].kind = NodeKind::Uplink;
        QString error;
        const QString mainPath = folder.filePath(QStringLiteral("Main.json"));
        QVERIFY2(MapFile::write(mainPath, main, error), qPrintable(error));
        QVERIFY2(MapFile::write(folder.filePath(QStringLiteral("5.Branch.json")), branch, error),
                 qPrintable(error));
        MainWindow window;
        window.openMap(mainPath);
        window.show();
        MapView *view = window.findChild<MapView *>();
        QVERIFY(view);
        const auto click = [view](const QPointF &position) {
            QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier,
                              view->mapFromScene(position));
        };
        QCOMPARE(window.windowTitle(), QStringLiteral("Main - Pingala"));
        click(QPointF(400, 0)); // the pill
        QCOMPARE(window.windowTitle(), QStringLiteral("Branch - Pingala"));
        click(QPointF(400, 0)); // a node of the branch: its window
        QCOMPARE(window.windowTitle(), QStringLiteral("Branch - Pingala"));
        QCOMPARE(view->infoNode(), 2);
        click(view->mapScene()->nodeBounds(1).center()); // the way back
        QCOMPARE(window.windowTitle(), QStringLiteral("Main - Pingala"));

        // An edit of the branch keeps the map above it, a main one or not.
        main.isMain = false;
        QVERIFY2(MapFile::write(mainPath, main, error), qPrintable(error));
        window.openMap(mainPath);
        click(QPointF(400, 0));
        QCOMPARE(window.windowTitle(), QStringLiteral("Branch - Pingala"));
        MapEditor *editor = window.findChild<MapEditor *>();
        QVERIFY(editor);
        editor->setFlag({2}, &MapNode::maintenance, true);
        // The marks are those of the pill, not of the way back.
        const auto menuAt = [view](const QPointF &position) {
            QStringList texts;
            bool done = false;
            QTimer::singleShot(300, [&texts, &done] {
                done = true;
                QMenu *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
                if (!menu)
                    return;
                const QList<QAction *> actions = menu->actions();
                for (const QAction *action : actions)
                    texts.append(action->text());
                menu->close();
            });
            QTest::mouseClick(view->viewport(), Qt::RightButton, Qt::NoModifier,
                              view->mapFromScene(position));
            // The menu opens after the click, not in it.
            while (!done)
                QTest::qWait(50);
            return texts;
        };
        QStringList texts = menuAt(view->mapScene()->nodeBounds(1).center());
        QVERIFY(texts.contains(QStringLiteral("Back")));
        QVERIFY(!texts.contains(QStringLiteral("Start maintenance")));
        QVERIFY(!texts.contains(QStringLiteral("Always")));
        texts = menuAt(QPointF(400, 0));
        QVERIFY(texts.contains(QStringLiteral("End maintenance")));
        QVERIFY(texts.contains(QStringLiteral("Always")));
        click(view->mapScene()->nodeBounds(1).center());
        QCOMPARE(window.windowTitle(), QStringLiteral("Main - Pingala"));
        QVERIFY(window.close());
    }

    void outsideChangeIsKept()
    {
        QTemporaryDir folder;
        const QString mainPath = writeBranchedMaps(folder);
        const QDir bak(QFileInfo(JsonFile::backupPath(mainPath)).absolutePath());
        MainWindow window;
        window.openMap(mainPath);
        window.show();
        MapView *view = window.findChild<MapView *>();
        MapEditor *editor = window.findChild<MapEditor *>();
        QVERIFY(view && editor);
        const auto tells = [&window] {
            const QList<QLabel *> labels = window.findChildren<QLabel *>();
            return std::any_of(labels.cbegin(), labels.cend(), [](const QLabel *label) {
                return label->text().contains(QStringLiteral("changed by another program"));
            });
        };
        const auto click = [view](const QPointF &position) {
            QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier,
                              view->mapFromScene(position));
        };
        // Its own changes, there and back, are nobody else's.
        editor->setFlag({1}, &MapNode::maintenance, true);
        click(QPointF(400, 0)); // the pill
        editor->setFlag({2}, &MapNode::maintenance, true);
        editor->setFlag({2}, &MapNode::roundTheClock, true);
        click(view->mapScene()->nodeBounds(1).center()); // the way back
        click(QPointF(400, 0));
        QCOMPARE(window.windowTitle(), QStringLiteral("Branch - Pingala"));
        editor->setFlag({2}, &MapNode::maintenance, false);
        click(view->mapScene()->nodeBounds(1).center());
        editor->setFlag({1}, &MapNode::maintenance, false);
        QCOMPARE(bak.entryList(QDir::Files).size(), 2); // the backups
        QVERIFY(!tells());

        QFile file(mainPath);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("{ by hand");
        file.close();
        editor->setFlag({1}, &MapNode::maintenance, true);
        QVERIFY(tells());
        const QStringList kept = bak.entryList(QDir::Files);
        QCOMPARE(kept.size(), 3);
        const bool found = std::any_of(kept.cbegin(), kept.cend(), [&bak](const QString &name) {
            QFile copy(bak.filePath(name));
            return copy.open(QIODevice::ReadOnly) && copy.readAll() == "{ by hand";
        });
        QVERIFY(found);
        editor->setFlag({1}, &MapNode::maintenance, false); // no copy at every step
        QCOMPARE(bak.entryList(QDir::Files).size(), 3);
        QVERIFY(window.close());
    }

    void backupIsOfMapAsOpened()
    {
        QTemporaryDir folder;
        const QString mainPath = writeBranchedMaps(folder);
        MainWindow window;
        window.openMap(mainPath);
        window.show();
        MapView *view = window.findChild<MapView *>();
        MapEditor *editor = window.findChild<MapEditor *>();
        QVERIFY(view && editor);
        const auto click = [view](const QPointF &position) {
            QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier,
                              view->mapFromScene(position));
        };
        editor->setFlag({1}, &MapNode::maintenance, true);
        click(QPointF(400, 0)); // the pill
        QCOMPARE(window.windowTitle(), QStringLiteral("Branch - Pingala"));
        click(view->mapScene()->nodeBounds(1).center()); // the way back
        QCOMPARE(window.windowTitle(), QStringLiteral("Main - Pingala"));
        editor->setFlag({1}, &MapNode::roundTheClock, true);
        NetworkMap backup;
        QString error;
        QVERIFY2(MapFile::read(JsonFile::backupPath(mainPath), backup, error),
                 qPrintable(error));
        QVERIFY(!backup.nodes.at(0).maintenance);
        QVERIFY(window.close());
    }

    void discardedChangesAreGone()
    {
        QTemporaryDir folder;
        const QString mainPath = writeBranchedMaps(folder);
        // In the place of the folder of the backups: nothing can be saved.
        QFile inTheWay(QFileInfo(JsonFile::backupPath(mainPath)).absolutePath());
        QVERIFY(inTheWay.open(QIODevice::WriteOnly));
        inTheWay.close();
        MainWindow window;
        window.openMap(mainPath);
        window.show();
        MapView *view = window.findChild<MapView *>();
        MapEditor *editor = window.findChild<MapEditor *>();
        QVERIFY(view && editor);
        const auto click = [view](const QPointF &position) {
            QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier,
                              view->mapFromScene(position));
        };
        const auto answer = [](QMessageBox::StandardButton button) {
            QTimer::singleShot(300, [button] {
                QMessageBox *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
                if (box && box->button(button))
                    box->button(button)->click();
            });
        };
        click(QPointF(400, 0)); // the pill
        QCOMPARE(window.windowTitle(), QStringLiteral("Branch - Pingala"));
        editor->setFlag({2}, &MapNode::maintenance, true);

        answer(QMessageBox::Cancel);
        click(view->mapScene()->nodeBounds(1).center()); // the way back
        QCOMPARE(window.windowTitle(), QStringLiteral("Branch - Pingala"));
        QVERIFY(editor->map().nodes.at(1).maintenance);

        answer(QMessageBox::Discard);
        click(view->mapScene()->nodeBounds(1).center());
        QCOMPARE(window.windowTitle(), QStringLiteral("Main - Pingala"));
        click(QPointF(400, 0));
        QCOMPARE(window.windowTitle(), QStringLiteral("Branch - Pingala"));
        QVERIFY(!editor->map().nodes.at(1).maintenance);
        QVERIFY(window.close());
    }

    void switchIsPressedAnywhere()
    {
        ToggleSwitch toggle;
        toggle.resize(toggle.sizeHint());
        toggle.show();
        const auto hasColor = [&toggle] {
            const QImage image = toggle.grab().toImage();
            return image.pixelColor(image.rect().center())
                   == toggle.palette().color(QPalette::Highlight);
        };
        QVERIFY(!hasColor());
        QTest::mouseClick(&toggle, Qt::LeftButton, Qt::NoModifier,
                          QPoint(toggle.width() - 3, toggle.height() / 2));
        QVERIFY(toggle.isChecked());
        QVERIFY(hasColor());
        QTest::keyClick(&toggle, Qt::Key_Space);
        QVERIFY(!toggle.isChecked());
    }

    void tellsThatPingIsPaused()
    {
        const auto isTold = [] {
            MainWindow window;
            window.openMap(QStringLiteral("/nowhere.json"));
            const QList<QLabel *> labels = window.findChildren<QLabel *>();
            return std::any_of(labels.cbegin(), labels.cend(), [](const QLabel *label) {
                return label->text().contains(MainWindow::tr("Not pinging"));
            });
        };
        QVERIFY(!AppSettings::pingPaused()); // the usual one
        QVERIFY(!isTold());
        AppSettings::setPingPaused(true);
        QVERIFY(isTold());
        AppSettings::setPingPaused(false);
    }

    void asksBeforeQuitting()
    {
        AppSettings::setConfirmQuit(true);
        MainWindow window;
        window.openMap(QStringLiteral("/nowhere.json"));
        window.show();
        int asked = 0;
        const auto answer = [&asked](QMessageBox::StandardButton button) {
            QTimer::singleShot(300, [&asked, button] {
                auto *question = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
                if (!question)
                    return;
                ++asked;
                question->button(button)->click();
            });
        };
        answer(QMessageBox::Cancel);
        QVERIFY(!window.close());
        QVERIFY(window.isVisible());
        answer(QMessageBox::Yes);
        QVERIFY(window.close());
        QCOMPARE(asked, 2);
        AppSettings::setConfirmQuit(false);
    }

    void menuIsBehindOneButton()
    {
        MainWindow window;
        window.openMap(QStringLiteral("/nowhere.json"));
        window.show();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        QPushButton *button = nullptr;
        const QList<QPushButton *> buttons = window.findChildren<QPushButton *>();
        for (QPushButton *each : buttons) {
            if (each->menu())
                button = each;
        }
        // Also where there is no map: one is to be chosen or made.
        QVERIFY(button && button->isVisible());
        QWidget *pages = button->parentWidget();
        QCOMPARE(pages->childAt(button->geometry().center()), button);
        // And over a map opened after that.
        QTemporaryDir folder;
        const QString path = folder.filePath(QStringLiteral("a.json"));
        QString error;
        QVERIFY2(MapFile::write(path, NetworkMap(), error), qPrintable(error));
        window.openMap(path);
        QCOMPARE(pages->childAt(button->geometry().center()), button);

        // The keys work while the menu is closed, those of its submenus too.
        QAction *lock = nullptr;
        const QList<QAction *> actions = window.findChildren<QAction *>();
        for (QAction *action : actions) {
            if (action->shortcut() == QKeySequence(Qt::CTRL | Qt::Key_L))
                lock = action;
        }
        QVERIFY(lock);
        QCOMPARE(lock->text(), QStringLiteral("Unlock"));
        QTest::keyClick(&window, Qt::Key_L, Qt::ControlModifier);
        QCOMPARE(lock->text(), QStringLiteral("Lock"));
    }

    void screensaverGivesWayToUser()
    {
        ScreenSchedule schedule;
        schedule.workDays.clear(); // whenever this test runs
        AppSettings::setScreenSchedule(schedule);
        MainWindow window;
        window.show();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        ScreenKeeper *keeper = window.findChild<ScreenKeeper *>();
        Screensaver *screensaver = window.findChild<Screensaver *>();
        QVERIFY(keeper && screensaver);
        const QDateTime night(QDate(2026, 12, 20), QTime(23, 0));
        const qint64 minute = 60000;
        keeper->check(night, 10 * minute - 1);
        QVERIFY(!screensaver->isVisible());
        keeper->check(night, 10 * minute);
        QVERIFY(screensaver->isVisible());
        QTest::qWait(1200); // its own check leaves it on
        QVERIFY(screensaver->isVisible());

        // The key brings the map back, and does nothing else.
        QTest::keyClick(&window, Qt::Key_F11);
        QVERIFY(!screensaver->isVisible());
        QVERIFY(!window.isFullScreen());
        QTest::keyClick(&window, Qt::Key_F11);
        QVERIFY(window.isFullScreen());
        QTest::keyClick(&window, Qt::Key_F11);

        // So does the mouse.
        keeper->check(night, 10 * minute);
        QVERIFY(screensaver->isVisible());
        QTest::mouseClick(screensaver, Qt::LeftButton);
        QVERIFY(!screensaver->isVisible());

        // Work begins by the clock.
        schedule = ScreenSchedule();
        keeper->check(night, 10 * minute);
        QSignalSpy began(keeper, &ScreenKeeper::workBegan);
        keeper->setSchedule(schedule);
        keeper->check(night, 10 * minute);
        began.clear();
        keeper->check(QDateTime(QDate(2026, 12, 21), QTime(7, 30)), 20 * minute);
        QVERIFY(!screensaver->isVisible());
        QCOMPARE(began.size(), 1);
        AppSettings::setScreenSchedule(ScreenSchedule());
    }

    void buttonStartsScreensaver()
    {
        ScreenSchedule schedule;
        schedule.screensaver = false; // always the hours of the map
        AppSettings::setScreenSchedule(schedule);
        QTemporaryDir folder;
        const QString path = folder.filePath(QStringLiteral("a.json"));
        QString error;
        QVERIFY2(MapFile::write(path, NetworkMap(), error), qPrintable(error));
        MainWindow window;
        window.openMap(path);
        window.show();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        QPushButton *button = nullptr;
        const QList<QPushButton *> buttons = window.findChildren<QPushButton *>();
        for (QPushButton *each : buttons) {
            if (each->toolTip() == QStringLiteral("Screensaver"))
                button = each;
        }
        QVERIFY(button && button->isVisible());
        Screensaver *screensaver = window.findChild<Screensaver *>();
        QTest::mouseClick(button, Qt::LeftButton);
        QVERIFY(screensaver->isVisible());
        QTest::qWait(1200); // the hours do not end it
        QVERIFY(screensaver->isVisible());
        QTest::keyClick(&window, Qt::Key_A);
        QVERIFY(!screensaver->isVisible());
        AppSettings::setScreenSchedule(ScreenSchedule());
    }

    void screensaverHidesDialogs()
    {
        MainWindow window;
        window.openMap(QStringLiteral("/nowhere.json"));
        window.show();
        ScreenKeeper *keeper = window.findChild<ScreenKeeper *>();
        QVERIFY(keeper);
        QDialog beside(&window);
        beside.show();
        QInputDialog dialog(&window);
        dialog.setTextValue(QStringLiteral("before"));
        bool shownBefore = false;
        bool hidden = false;
        bool shownAfter = false;
        QTimer::singleShot(200, [&] {
            shownBefore = dialog.isVisible() && beside.isVisible();
            dialog.setTextValue(QStringLiteral("typed"));
            keeper->startScreensaver();
        });
        QTimer::singleShot(500, [&] {
            hidden = !dialog.isVisible() && !beside.isVisible();
            QTest::keyClick(&window, Qt::Key_A);
        });
        QTimer::singleShot(800, [&] {
            shownAfter = dialog.isVisible() && beside.isVisible();
            dialog.accept();
        });
        QCOMPARE(execDialog(dialog), int(QDialog::Accepted));
        QVERIFY(shownBefore);
        QVERIFY(hidden);
        QVERIFY(shownAfter);
        QCOMPARE(dialog.textValue(), QStringLiteral("typed"));
        QVERIFY(window.close());
    }

    void screensaverMoves()
    {
        QVERIFY(Screensaver::closedCurve(QPolygonF()).isEmpty());
        const QPainterPath curve =
            Screensaver::closedCurve({QPointF(0, 0), QPointF(100, 0), QPointF(0, 100)});
        QCOMPARE(curve.currentPosition(), curve.pointAtPercent(0));
        Screensaver screensaver;
        screensaver.resize(400, 300);
        screensaver.show();
        const QImage first = screensaver.grab().toImage();
        QVERIFY(pixelsOf(first, Qt::black) > 400 * 300 / 2);
        QVERIFY(pixelsOf(first, Qt::black) < 400 * 300);
        QTRY_VERIFY(screensaver.grab().toImage() != first);
    }

    void remembersFullScreen()
    {
        const auto fullScreenAction = [](const MainWindow &window) {
            const QList<QAction *> actions = window.findChildren<QAction *>();
            for (QAction *action : actions) {
                if (action->shortcut() == QKeySequence(Qt::Key_F11))
                    return action;
            }
            return static_cast<QAction *>(nullptr);
        };
        {
            MainWindow window;
            window.show();
            QAction *action = fullScreenAction(window);
            QVERIFY(action);
            QVERIFY(!window.isFullScreen() && !action->isChecked());
            action->trigger();
            QVERIFY(window.isFullScreen() && action->isChecked());
            action->trigger();
            QVERIFY(!window.isFullScreen() && !action->isChecked());
            window.showFullScreen(); // not by the action
            QVERIFY(action->isChecked());
            QVERIFY(window.close());
        }
        MainWindow window;
        window.show();
        QVERIFY(window.isFullScreen());
        QVERIFY(fullScreenAction(window)->isChecked());
    }

    void escapeLeavesFullScreen()
    {
        QTemporaryDir folder;
        const QString path = folder.filePath(QStringLiteral("a.json"));
        NetworkMap map = sampleMap();
        for (MapNode &node : map.nodes)
            node.host.clear(); // nothing is pinged here
        QString error;
        QVERIFY2(MapFile::write(path, map, error), qPrintable(error));
        MainWindow window;
        window.openMap(path);
        window.showFullScreen();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        MapView *view = window.findChild<MapView *>();
        MapEditor *editor = window.findChild<MapEditor *>();
        QVERIFY(view && editor);
        // First it lets go what is selected.
        QTest::keyClick(&window, Qt::Key_L, Qt::ControlModifier);
        QVERIFY(!editor->isLocked());
        QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier,
                          view->mapFromScene(QPointF(400, 0)));
        QVERIFY(!editor->selection().isEmpty());
        QTest::keyClick(view, Qt::Key_Escape);
        QVERIFY(editor->selection().isEmpty());
        QVERIFY(window.isFullScreen());
        QTest::keyClick(view, Qt::Key_Escape);
        QVERIFY(!window.isFullScreen());
        // No harm out of it.
        QTest::keyClick(view, Qt::Key_Escape);
        QVERIFY(window.isVisible() && !window.isFullScreen());
    }

    void lockedMenuMarksNodes()
    {
        QTemporaryDir folder;
        const QString path = folder.filePath(QStringLiteral("a.json"));
        NetworkMap map = sampleMap();
        for (MapNode &node : map.nodes)
            node.host.clear(); // nothing is pinged here
        QString error;
        QVERIFY2(MapFile::write(path, map, error), qPrintable(error));
        MainWindow window;
        window.openMap(path);
        window.show();
        MapView *view = window.findChild<MapView *>();
        MapEditor *editor = window.findChild<MapEditor *>();
        QVERIFY(view && editor && editor->isLocked());
        for (bool marked : {true, false}) {
            QTimer::singleShot(300, [] {
                QMenu *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
                if (!menu)
                    return;
                const QList<QAction *> actions = menu->actions();
                for (QAction *action : actions) {
                    if (action->text() == QStringLiteral("Always"))
                        menu->setActiveAction(action);
                }
                QTest::keyClick(menu, Qt::Key_Return);
                menu->close(); // not chosen: the test must not stop here
            });
            QTest::mouseClick(view->viewport(), Qt::RightButton, Qt::NoModifier,
                              view->mapFromScene(QPointF(400, 0)));
            QTRY_COMPARE(editor->map().nodes.at(1).roundTheClock, marked);
            QVERIFY(!editor->map().nodes.at(0).roundTheClock);
        }
    }

    void menuEditsMap()
    {
        const QString path =
            QDir(AppSettings::mapsFolder()).filePath(QStringLiteral("menu.json"));
        QVERIFY(QDir().mkpath(AppSettings::mapsFolder()));
        NetworkMap map = sampleMap();
        for (MapNode &node : map.nodes)
            node.host.clear(); // nothing is pinged here
        QString error;
        QVERIFY2(MapFile::write(path, map, error), qPrintable(error));
        MainWindow window;
        window.openMap(path);
        window.show();
        MapView *view = window.findChild<MapView *>();
        MapEditor *editor = window.findChild<MapEditor *>();
        QVERIFY(view && editor);

        // Chooses an item of the menu once it is open; closes one left open,
        // which would stop the test for good.
        const auto choose = [](const QString &text) {
            QTimer::singleShot(300, [text] {
                QMenu *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
                if (!menu)
                    return;
                const QList<QAction *> actions = menu->actions();
                for (QAction *action : actions) {
                    if (action->text() == text)
                        menu->setActiveAction(action);
                }
                QTest::keyClick(menu, Qt::Key_Return);
            });
            QTimer::singleShot(3000, [] {
                if (QWidget *menu = QApplication::activePopupWidget())
                    menu->close();
                if (QWidget *question = QApplication::activeModalWidget())
                    question->close();
            });
        };
        // That of a locked map offers the maintenance of a node.
        QVERIFY(editor->isLocked());
        choose(QStringLiteral("Start maintenance"));
        QTest::mouseClick(view->viewport(), Qt::RightButton, Qt::NoModifier,
                          view->mapFromScene(QPointF(400, 0)));
        QTRY_VERIFY(editor->map().nodes.at(1).maintenance);
        QVERIFY(!editor->map().nodes.at(0).maintenance);
        QVERIFY(editor->isLocked());
        QVERIFY(editor->selection().isEmpty());
        // No other change, only to unlock it.
        choose(QStringLiteral("Unlock"));
        QTest::mouseClick(view->viewport(), Qt::RightButton, Qt::NoModifier,
                          view->mapFromScene(QPointF(400, 0)));
        QTRY_VERIFY(!editor->isLocked());
        QVERIFY(editor->selection().isEmpty());
        choose(QStringLiteral("Delete"));
        bool asked = false;
        QTimer::singleShot(1000, [&asked] {
            auto *question = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            asked = question != nullptr;
            if (question)
                question->button(QMessageBox::Yes)->click();
        });
        QTest::mouseClick(view->viewport(), Qt::RightButton, Qt::NoModifier,
                          view->mapFromScene(QPointF(400, 0)));
        QTRY_COMPARE(editor->map().nodes.size(), 1);
        QVERIFY(asked);
        QCOMPARE(editor->map().nodes.at(0).id, 1);
        QCOMPARE(view->mapScene()->nodeIds(), QList<int>{1});
        editor->undo();
        QCOMPARE(view->mapScene()->nodeIds().size(), 2);
        QVERIFY(window.close()); // nothing to ask
        QVERIFY(QFile::remove(path));
        QVERIFY(QFile::remove(JsonFile::backupPath(path)));
    }

    void loadsTranslations()
    {
        for (const QString &language : {QStringLiteral("uk"), QStringLiteral("ru")}) {
            QVERIFY(supportedLanguages().contains(language));
            QTranslator translator;
            QVERIFY(loadTranslation(translator, language));
            QVERIFY(!translator.translate("pingala::MainWindow", "&Quit").isEmpty());
        }
    }

    void switchesLanguage()
    {
        const auto quit = [] { return QCoreApplication::translate("pingala::MainWindow", "&Quit"); };
        AppSettings::setLanguage(QStringLiteral("ru"));
        installLanguage();
        const QString russian = quit();
        AppSettings::setLanguage(QStringLiteral("uk"));
        installLanguage();
        const QString ukrainian = quit();
        AppSettings::setLanguage(QStringLiteral("en"));
        installLanguage();
        QCOMPARE(quit(), QStringLiteral("&Quit"));
        QVERIFY(russian != ukrainian);
        QVERIFY(russian != quit());
        QVERIFY(ukrainian != quit());
    }

    void endBySystemAsksNothing()
    {
        AppSettings::setConfirmQuit(true);
        MainWindow window;
        window.show();
        window.endBySystem(); // a question would stop the test
        AppSettings::setConfirmQuit(false);
        QVERIFY(!window.isVisible());
        const QDate today = QDate::currentDate();
        QStringList errors;
        const QList<HistoryEvent> events =
            HistoryFiles::read(AppSettings::historyFolder(), today, today, errors);
        QVERIFY(!events.isEmpty());
        QVERIFY(events.last().kind == HistoryEvent::Kind::Stopped);
    }

    void markOnAutoShownBranchIsSaved()
    {
        QTemporaryDir folder;
        const QString mainPath = writeBranchedMaps(folder);
        const QString branchPath = folder.filePath(QStringLiteral("5.Branch.json"));
        NetworkMap branch;
        QString error;
        QVERIFY2(MapFile::read(branchPath, branch, error), qPrintable(error));
        branch.nodes[1].host = QStringLiteral("127.0.0.2");
        QVERIFY2(MapFile::write(branchPath, branch, error), qPrintable(error));
        const MonitorConfig usual = AppSettings::monitorConfig();
        MonitorConfig quick = usual;
        quick.intervalMs = INTERVAL_MS_RANGE.least;
        quick.timeoutMs = INTERVAL_MS_RANGE.least;
        quick.downAfter = DOWN_AFTER_RANGE.least;
        AppSettings::setMonitorConfig(quick);
        auto pinger = std::make_unique<FakePinger>();
        pinger->outcome = PingOutcome::Timeout;
        MainWindow window(false, nullptr, std::move(pinger));
        AppSettings::setMonitorConfig(usual);
        window.openMap(mainPath);
        window.show();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        MapView *view = window.findChild<MapView *>();
        MapEditor *editor = window.findChild<MapEditor *>();
        QVERIFY(view && editor);
        // The node of the branch falls, and the branch is shown for it.
        QTRY_COMPARE(window.windowTitle(), QStringLiteral("Branch - Pingala"));

        QTimer::singleShot(300, [] {
            QMenu *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
            if (!menu)
                return;
            const QList<QAction *> actions = menu->actions();
            for (QAction *action : actions) {
                if (action->text() == QStringLiteral("Start maintenance"))
                    menu->setActiveAction(action);
            }
            QTest::keyClick(menu, Qt::Key_Return);
        });
        QTimer::singleShot(3000, [] {
            if (QWidget *menu = QApplication::activePopupWidget())
                menu->close(); // not chosen: the test must not stop here
        });
        QTest::mouseClick(view->viewport(), Qt::RightButton, Qt::NoModifier,
                          view->mapFromScene(QPointF(400, 0)));

        // Nothing is down any more: the main map is back, with no step of the
        // branch to be undone on it.
        QTRY_COMPARE(window.windowTitle(), QStringLiteral("Main - Pingala"));
        QVERIFY(!editor->undoStack().canUndo());
        QVERIFY2(MapFile::read(branchPath, branch, error), qPrintable(error));
        QVERIFY(branch.nodes.at(1).maintenance);
        NetworkMap main;
        QVERIFY2(MapFile::read(mainPath, main, error), qPrintable(error));
        QCOMPARE(main.nodes.at(1).branch, 5);
    }

private:
    QTemporaryDir m_home;
};

QTEST_MAIN(TestMapView)
#include "test_mapview.moc"
