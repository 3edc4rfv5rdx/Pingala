#include "mainwindow.h"

#include "alarms.h"
#include "appsettings.h"
#include "jsonio.h"
#include "language.h"
#include "mapscene.h"
#include "mapview.h"
#include "monitor.h"
#include "networkmap.h"
#include "pictureshift.h"
#include "propertiesdialog.h"
#include "screenkeeper.h"
#include "screensaver.h"
#include "scriptnotifier.h"
#include "settingsdialog.h"
#include "statetext.h"
#include "statusline.h"
#include "theme.h"

#include <QAction>
#include <QCloseEvent>
#include <QCursor>
#include <QDir>
#include <QEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QInputDialog>
#include <QKeyEvent>
#include <QKeySequence>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPalette>
#include <QPushButton>
#include <QRegularExpression>
#include <QStackedWidget>
#include <QTime>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

namespace netmon {

namespace {

const QSize DEFAULT_WINDOW_SIZE(1280, 720);
const int MESSAGE_MARGIN = 40;
const char MAP_FILE_FILTER[] = "*.json";
const char MAP_FILE_SUFFIX[] = ".json";
// Not allowed in the name of a file on one system or another.
const char WRONG_NAME_PATTERN[] = R"(^\.|[/\\:*?"<>|])";
// Of the menu and the properties: the map is edited on a TV.
const int EDIT_TEXT_PIXELS = 22;
const int MESSAGE_TEXT_PIXELS = 20;
const int OVERLAY_TEXT_PIXELS = 24;
const int OVERLAY_GAP = 20;
const char SCREENSAVER_SIGN[] = "\u263E"; // a moon
const char MESSAGE_TIME_FORMAT[] = "HH:mm:ss";
const int SUMMARY_WIDTH = 500;
const char MENU_SIGN[] = "\u2630"; // three lines
const QPoint MENU_BUTTON_PLACE(PictureShift::MAX_SHIFT, PictureShift::MAX_SHIFT);
// Between the button and the name of the map.
const int MENU_BUTTON_GAP = 20;
const int BANNER_MARGIN = 10;
const int STATS_INTERVAL_MS = 1000;

// The maps in the maps folder, by name.
QStringList mapFiles()
{
    const QDir folder(AppSettings::mapsFolder());
    QStringList paths;
    const QStringList names =
        folder.entryList({QLatin1String(MAP_FILE_FILTER)}, QDir::Files, QDir::Name | QDir::IgnoreCase);
    for (const QString &name : names)
        paths.append(folder.filePath(name));
    return paths;
}

QString mapName(const QString &path)
{
    return QFileInfo(path).completeBaseName();
}

void setTextPixels(QWidget *widget, int pixels)
{
    QFont font = widget->font();
    font.setPixelSize(pixels);
    widget->setFont(font);
}

// A label for large messages; their text may hold paths and words out of the
// user's files, and commands to copy.
QLabel *messageLabel(int margin)
{
    QLabel *label = new QLabel;
    label->setAlignment(Qt::AlignCenter);
    label->setMargin(margin);
    label->setWordWrap(true);
    label->setTextFormat(Qt::PlainText);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    setTextPixels(label, MESSAGE_TEXT_PIXELS);
    return label;
}

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_screens(new QStackedWidget(this))
    , m_screensaver(new Screensaver)
    , m_pages(new QStackedWidget)
    , m_view(new MapView)
    , m_message(messageLabel(MESSAGE_MARGIN))
    , m_banner(messageLabel(BANNER_MARGIN))
    , m_monitor(new Monitor(AppSettings::monitorConfig(), Pinger::create(), this))
    , m_alarms(new Alarms(this))
    , m_screenKeeper(new ScreenKeeper(AppSettings::screenSchedule(), this))
    , m_notifier(new ScriptNotifier(ScriptNotifier::GATHER_MS, this))
    , m_pictureShift(new PictureShift(this))
    , m_editor(new MapEditor(this))
    , m_status(new StatusLine)
    , m_screensaverButton(new QPushButton)
    , m_lockButton(new QPushButton)
    , m_acknowledgeButton(new QPushButton)
    , m_summary(new QFrame)
    , m_summaryText(new QLabel)
    , m_summaryButton(new QPushButton)
    , m_menuButton(new QPushButton(m_pages))
{
    QPalette bannerPalette = m_banner->palette();
    bannerPalette.setColor(QPalette::Window, color::BANNER);
    m_banner->setPalette(bannerPalette);
    m_banner->setAutoFillBackground(true);
    m_banner->hide();

    m_pages->addWidget(m_view);
    m_pages->addWidget(m_message);
    QWidget *content = new QWidget;
    QVBoxLayout *layout = new QVBoxLayout(content);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(m_banner);
    layout->addWidget(m_pages, 1);
    m_screens->addWidget(content);
    m_screens->addWidget(m_screensaver);
    setCentralWidget(m_screens);
    createOverlays();
    createMenus();
    createMenuButton();

    connect(m_monitor, &Monitor::stateChanged, m_view->mapScene(), &MapScene::setNodeState);
    connect(m_monitor, &Monitor::conditionChanged, this, &MainWindow::showCondition);
    connect(m_monitor, &Monitor::reported, this, &MainWindow::reviewAlarms);
    connect(m_alarms, &Alarms::pendingChanged, this, &MainWindow::showAlarms);
    connect(m_alarms, &Alarms::backgroundChanged, m_view, &MapView::setFlash);
    connect(m_alarms, &Alarms::blinked, m_view->mapScene(), &MapScene::setDim);
    m_alarms->setConfig(AppSettings::alarmConfig());
    connect(m_screenKeeper, &ScreenKeeper::screensaverChanged, this,
            &MainWindow::showScreensaver);
    connect(m_screenKeeper, &ScreenKeeper::workBegan, this, &MainWindow::beginWork);
    connect(m_screenKeeper, &ScreenKeeper::workEnded, this, &MainWindow::endWork);
    m_notifier->setScript(m_screenKeeper->schedule().notifyScript);
    connect(m_notifier, &ScriptNotifier::errorChanged, this, &MainWindow::showCondition);
    connect(m_pictureShift, &PictureShift::shifted, this, [this](const QPoint &shift) {
        m_view->setShift(shift);
        m_menuButton->move(MENU_BUTTON_PLACE + shift);
    });
    QTimer *statsTimer = new QTimer(this);
    connect(statsTimer, &QTimer::timeout, this, &MainWindow::showStats);
    statsTimer->start(STATS_INTERVAL_MS);

    if (!restoreGeometry(AppSettings::windowGeometry()))
        resize(DEFAULT_WINDOW_SIZE);
}

MainWindow::~MainWindow()
{
    // The steps are deleted after this window has ceased to be one, and tell
    // of it.
    disconnect(&m_editor->undoStack(), nullptr, this, nullptr);
}

void MainWindow::createEditMenu()
{
    m_editMenu = new QMenu(this);
    const auto add = [&](const QKeySequence &keys, auto step) {
        QAction *action = m_editMenu->addAction(QString());
        action->setShortcut(keys);
        connect(action, &QAction::triggered, this, step);
        return action;
    };
    m_undoAction = add(QKeySequence::Undo, [this] { m_editor->undo(); });
    m_redoAction = add(QKeySequence::Redo, [this] { m_editor->redo(); });
    m_editMenu->addSeparator();
    m_duplicateAction =
        add(QKeySequence(Qt::CTRL | Qt::Key_D), [this] { m_editor->copySelected(); });
    m_deleteAction = add(QKeySequence::Delete, [this] { removeSelected(); });
    m_editMenu->addSeparator();
    m_largerAction = add(QKeySequence::ZoomIn, [this] { m_editor->enlargeItems(1); });
    // The plus without Shift too.
    m_largerAction->setShortcuts(
        {QKeySequence(QKeySequence::ZoomIn), QKeySequence(Qt::CTRL | Qt::Key_Equal)});
    m_smallerAction = add(QKeySequence::ZoomOut, [this] { m_editor->enlargeItems(-1); });
    m_editMenu->addSeparator();
    m_lockAction = m_editMenu->addAction(QString(), this,
                                         [this] { lockMap(!m_editor->isLocked()); });
    m_lockAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_L));

    connect(m_editor, &MapEditor::mapEdited, this, &MainWindow::takeEditedMap);
    connect(m_editor, &MapEditor::dragged, this, &MainWindow::drawEditedMap);
    // Later: the view must be done with the mouse before a dialog or a menu opens.
    connect(m_editor, &MapEditor::propertiesWanted, this, &MainWindow::editProperties,
            Qt::QueuedConnection);
    connect(m_view, &MapView::menuWanted, this, &MainWindow::showMenu, Qt::QueuedConnection);
    connect(m_editor, &MapEditor::selectionChanged, this, &MainWindow::enableEditActions);
    const QUndoStack *steps = &m_editor->undoStack();
    connect(steps, &QUndoStack::canUndoChanged, this, &MainWindow::enableEditActions);
    connect(steps, &QUndoStack::canRedoChanged, this, &MainWindow::enableEditActions);
    m_view->setEditor(m_editor);
    lockMap(true);
}

void MainWindow::enableEditActions()
{
    const bool editable = m_hasMap && !m_editor->isLocked();
    const bool selected = editable && !m_editor->selection().isEmpty();
    m_undoAction->setEnabled(editable && m_editor->undoStack().canUndo());
    m_redoAction->setEnabled(editable && m_editor->undoStack().canRedo());
    m_duplicateAction->setEnabled(selected);
    m_deleteAction->setEnabled(selected);
    const int percent = m_editor->map().itemPercent;
    m_largerAction->setEnabled(editable && percent < MAX_ITEM_PERCENT);
    m_smallerAction->setEnabled(editable && percent > MIN_ITEM_PERCENT);
    m_lockAction->setEnabled(m_hasMap);
    m_propertiesAction->setEnabled(editable);
    m_fitAction->setEnabled(m_hasMap);
}

void MainWindow::nameLockAction()
{
    m_lockAction->setText(m_editor->isLocked() ? tr("Unlock") : tr("Lock"));
}

void MainWindow::lockMap(bool locked)
{
    m_editor->setLocked(locked);
    m_view->mapScene()->setAllAddressesShown(!locked);
    m_lockButton->setVisible(!locked);
    nameLockAction();
    if (locked) {
        m_pictureShift->start();
        if (m_view->isFitted())
            m_view->fitMap(); // parts may have been moved outside
    } else {
        m_pictureShift->stop(); // the map stands still under the mouse
    }
    enableEditActions();
}

QString MainWindow::selectionText() const
{
    const NetworkMap &map = m_editor->map();
    const MapSelection &selection = m_editor->selection();
    const auto nameOf = [&map](int id) { return map.nodes.at(nodeIndex(map, id)).name; };
    if (selection.count() != 1)
        return tr("%1 items").arg(selection.count());
    if (!selection.nodes.isEmpty())
        return nameOf(*selection.nodes.constBegin());
    if (!selection.links.isEmpty()) {
        const MapLink &link = map.links.at(*selection.links.constBegin());
        return nameOf(link.from) + QLatin1String(" - ") + nameOf(link.to);
    }
    const QString title = map.areas.at(*selection.areas.constBegin()).title;
    return title.isEmpty() ? tr("area") : title;
}

void MainWindow::removeSelected()
{
    if (m_editor->selection().isEmpty())
        return;
    QMessageBox question(QMessageBox::Question, tr("Delete"),
                         tr("Delete %1?").arg(selectionText()),
                         QMessageBox::Yes | QMessageBox::Cancel, this);
    question.setTextFormat(Qt::PlainText); // names come from the user
    question.setDefaultButton(QMessageBox::Yes);
    setTextPixels(&question, EDIT_TEXT_PIXELS);
    if (question.exec() == QMessageBox::Yes)
        m_editor->removeSelected();
}

bool MainWindow::editProperties()
{
    if (!m_hasMap || m_editor->isLocked() || m_editor->selection().count() > 1)
        return false;
    PropertiesDialog dialog(m_editor, m_monitor->config(), this);
    setTextPixels(&dialog, EDIT_TEXT_PIXELS);
    return dialog.exec() == QDialog::Accepted;
}

void MainWindow::editSettings()
{
    const QString language = AppSettings::language();
    SettingsDialog dialog(m_monitor->config(), m_alarms->config(), m_screenKeeper->schedule(),
                          language, this);
    setTextPixels(&dialog, EDIT_TEXT_PIXELS);
    if (dialog.exec() != QDialog::Accepted)
        return;
    AppSettings::setMonitorConfig(dialog.config());
    AppSettings::setAlarmConfig(dialog.alarms());
    m_alarms->setConfig(dialog.alarms());
    AppSettings::setScreenSchedule(dialog.schedule());
    m_screenKeeper->setSchedule(dialog.schedule());
    m_notifier->setScript(dialog.schedule().notifyScript);
    m_monitor->setConfig(dialog.config(), watchedMap());
    if (dialog.language() != language) {
        AppSettings::setLanguage(dialog.language());
        installLanguage();
    }
}

NetworkMap MainWindow::watchedMap() const
{
    const bool rests =
        !m_screenKeeper->isWorkTime() && m_screenKeeper->schedule().onlyRoundTheClock;
    return rests ? restingMap(m_editor->map()) : m_editor->map();
}

bool MainWindow::haveFlag(const QSet<int> &nodes, bool MapNode::*flag) const
{
    const QList<MapNode> &all = m_editor->map().nodes;
    return std::all_of(all.cbegin(), all.cend(), [&nodes, flag](const MapNode &node) {
        return node.*flag || !nodes.contains(node.id);
    });
}

MainWindow::NodeMarks MainWindow::addMarks(QMenu &menu, const QSet<int> &nodes)
{
    NodeMarks marks;
    marks.maintenance = menu.addAction(haveFlag(nodes, &MapNode::maintenance)
                                           ? tr("End maintenance")
                                           : tr("Start maintenance"));
    marks.roundTheClock = menu.addAction(tr("Always"));
    marks.roundTheClock->setCheckable(true);
    marks.roundTheClock->setChecked(haveFlag(nodes, &MapNode::roundTheClock));
    return marks;
}

void MainWindow::applyMark(const NodeMarks &marks, const QAction *chosen, const QSet<int> &nodes)
{
    if (!chosen)
        return;
    if (chosen == marks.maintenance)
        m_editor->setFlag(nodes, &MapNode::maintenance,
                          !haveFlag(nodes, &MapNode::maintenance));
    else if (chosen == marks.roundTheClock)
        m_editor->setFlag(nodes, &MapNode::roundTheClock, chosen->isChecked());
}

void MainWindow::showLockedMenu(const QPointF &position)
{
    QMenu menu(this);
    setTextPixels(&menu, EDIT_TEXT_PIXELS);
    m_editor->selectForMenu(position, 1 / m_view->currentScale());
    const QSet<int> nodes = m_editor->selection().nodes;
    NodeMarks marks;
    if (nodes.isEmpty()) {
        m_editor->endMenu(false); // nothing can be done with the rest
    } else {
        marks = addMarks(menu, nodes);
        menu.addSeparator();
    }
    menu.addActions({m_lockAction, m_fitAction});
    const QAction *chosen = menu.exec(QCursor::pos());
    m_editor->endMenu(false); // nothing stays selected
    applyMark(marks, chosen, nodes);
}

void MainWindow::showMenu(const QPointF &position)
{
    if (m_editor->isLocked()) {
        showLockedMenu(position);
        return;
    }

    QMenu menu(this);
    setTextPixels(&menu, EDIT_TEXT_PIXELS);
    m_editor->selectForMenu(position, 1 / m_view->currentScale());
    const MapSelection &selection = m_editor->selection();
    const bool single = selection.count() == 1;

    QAction *edit = nullptr;
    QAction *link = nullptr;
    NodeMarks marks;
    QAction *duplicate = nullptr;
    QAction *remove = nullptr;
    QAction *addNode = nullptr;
    QAction *addArea = nullptr;
    if (single)
        edit = menu.addAction(tr("Edit"));
    if (single && !selection.nodes.isEmpty()) {
        link = menu.addAction(tr("Link"));
        link->setEnabled(m_editor->map().nodes.size() > 1);
    }
    if (!selection.nodes.isEmpty())
        marks = addMarks(menu, selection.nodes);
    // A link is copied only together with its nodes.
    if (!selection.nodes.isEmpty() || !selection.areas.isEmpty())
        duplicate = menu.addAction(tr("Duplicate"));
    if (!selection.isEmpty())
        remove = menu.addAction(tr("Delete"));
    // In an area too: nodes stand there.
    if (selection.nodes.isEmpty() && selection.links.isEmpty()) {
        menu.addSeparator();
        addNode = menu.addAction(tr("New node"));
    }
    if (selection.isEmpty()) {
        addArea = menu.addAction(tr("New area"));
        menu.addSeparator();
        menu.addActions({m_undoAction, m_redoAction});
        menu.addSeparator();
        menu.addActions({m_lockAction, m_propertiesAction, m_fitAction});
    }

    const QAction *chosen = menu.exec(QCursor::pos());
    if (chosen && chosen == edit) {
        editProperties();
    } else if (chosen && chosen == link) {
        m_editor->startLink();
    } else if (chosen && chosen == duplicate) {
        m_editor->copySelected();
    } else if (chosen && chosen == remove) {
        removeSelected();
    } else if (chosen && (chosen == addNode || chosen == addArea)) {
        if (chosen == addNode)
            m_editor->addNodeAtMenu();
        else
            m_editor->addAreaAtMenu();
        // Given up before it has got its properties.
        if (!editProperties())
            m_editor->undo();
    }
    applyMark(marks, chosen, selection.nodes);
    m_editor->endMenu(chosen != nullptr);
}

void MainWindow::createMenus()
{
    m_mainMenu = new QMenu(this);
    m_mapListMenu = m_mainMenu->addMenu(QString());
    connect(m_mainMenu, &QMenu::aboutToShow, this, &MainWindow::listMaps);
    m_openAction = m_mainMenu->addAction(QString(), this, &MainWindow::browseForMap);
    m_openAction->setShortcut(QKeySequence(QKeySequence::Open));
    m_newAction = m_mainMenu->addAction(QString(), this, &MainWindow::createMap);
    m_newAction->setShortcut(QKeySequence(QKeySequence::New));
    m_mainMenu->addSeparator();
    m_propertiesAction = m_mainMenu->addAction(QString(), this, [this] {
        m_editor->clearSelection(); // of the map, not of a part of it
        editProperties();
    });
    m_fitAction = m_mainMenu->addAction(QString(), m_view, &MapView::fitMap);
    m_fitAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_0));
    // On the monitor the window is on; the geometry of the window keeps both
    // for the next start.
    m_fullScreenAction = m_mainMenu->addAction(QString(), this, [this] {
        setWindowState(windowState() ^ Qt::WindowFullScreen);
    });
    m_fullScreenAction->setCheckable(true);
    m_fullScreenAction->setShortcut(QKeySequence(Qt::Key_F11));
    m_mainMenu->addSeparator();
    m_acknowledgeAction = m_mainMenu->addAction(QString(), m_alarms, &Alarms::acknowledge);
    m_acknowledgeAction->setShortcut(QKeySequence(Qt::Key_Space));
    m_acknowledgeAction->setEnabled(false);
    m_mainMenu->addSeparator();
    m_settingsAction = m_mainMenu->addAction(QString(), this, &MainWindow::editSettings);
    m_mainMenu->addSeparator();
    m_quitAction = m_mainMenu->addAction(QString(), this, &QWidget::close);
    m_quitAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Q));

    createEditMenu();
    m_mainMenu->insertMenu(m_propertiesAction, m_editMenu);
    m_mainMenu->insertSeparator(m_propertiesAction);

    for (QMenu *menu : {m_mainMenu, m_mapListMenu, m_editMenu})
        setTextPixels(menu, EDIT_TEXT_PIXELS);
    // The keys of a menu work only in a window the menu belongs to.
    addAction(m_mainMenu->menuAction());
    retranslate();
}

void MainWindow::createOverlays()
{
    for (QPushButton *button : {m_lockButton, m_acknowledgeButton}) {
        setTextPixels(button, OVERLAY_TEXT_PIXELS);
        button->setFocusPolicy(Qt::NoFocus); // the keys stay with the map
        button->hide();
    }
    setTextPixels(m_status, OVERLAY_TEXT_PIXELS);
    m_screensaverButton->setText(QString::fromUtf8(SCREENSAVER_SIGN));
    setTextPixels(m_screensaverButton, OVERLAY_TEXT_PIXELS);
    m_screensaverButton->setFlat(true);
    m_screensaverButton->setFocusPolicy(Qt::NoFocus);
    const int side = m_screensaverButton->sizeHint().height();
    m_screensaverButton->setFixedSize(side, side);
    connect(m_screensaverButton, &QPushButton::clicked, m_screenKeeper,
            &ScreenKeeper::startScreensaver);
    QWidget *corner = new QWidget;
    QHBoxLayout *layout = new QHBoxLayout(corner);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(OVERLAY_GAP);
    layout->addWidget(m_status);
    layout->addWidget(m_screensaverButton);
    layout->addWidget(m_lockButton);
    m_view->addOverlay(corner, Qt::AlignTop | Qt::AlignRight);
    m_view->addOverlay(m_acknowledgeButton, Qt::AlignBottom | Qt::AlignHCenter);
    connect(m_lockButton, &QPushButton::clicked, this, [this] { lockMap(true); });

    m_summary->setFrameShape(QFrame::StyledPanel);
    m_summary->setAutoFillBackground(true);
    m_summary->hide();
    QVBoxLayout *summaryLayout = new QVBoxLayout(m_summary);
    m_summaryText->setTextFormat(Qt::PlainText);
    m_summaryText->setWordWrap(true);
    m_summaryText->setMinimumWidth(SUMMARY_WIDTH);
    setTextPixels(m_summaryText, OVERLAY_TEXT_PIXELS);
    setTextPixels(m_summaryButton, OVERLAY_TEXT_PIXELS);
    m_summaryButton->setFocusPolicy(Qt::NoFocus);
    summaryLayout->addWidget(m_summaryText);
    summaryLayout->addWidget(m_summaryButton, 0, Qt::AlignHCenter);
    m_view->addOverlay(m_summary, Qt::AlignCenter);
    connect(m_summaryButton, &QPushButton::clicked, m_summary, &QWidget::hide);
    connect(m_acknowledgeButton, &QPushButton::clicked, m_alarms, &Alarms::acknowledge);
}

QHash<int, NodeState> MainWindow::nodeStates() const
{
    QHash<int, NodeState> states;
    for (const MapNode &node : m_editor->map().nodes)
        states.insert(node.id, m_monitor->state(node.id));
    return states;
}

void MainWindow::reviewAlarms()
{
    const QHash<int, NodeState> states = nodeStates();
    // What rests gives no alarm, and nothing is to be known of it.
    m_alarms->update(watchedMap(), states, m_monitor->isOnline());
    m_status->setCounts(countStates(m_editor->map(), states));
    if (!m_screenKeeper->isWorkTime())
        notifyOfNodes(states);
}

void MainWindow::notifyOfNodes(const QHash<int, NodeState> &states)
{
    const QSet<int> changed =
        m_alarms->tracker().newlyFallen() + m_alarms->tracker().newlyRisen();
    const QString time = QTime::currentTime().toString(QLatin1String(MESSAGE_TIME_FORMAT));
    for (const MapNode &node : m_editor->map().nodes) {
        if (!changed.contains(node.id))
            continue;
        QStringList parts = {time, node.name, node.host};
        parts.removeAll(QString());
        // A node with no address that works again is only known not to be down.
        NodeState state = states.value(node.id);
        if (state == NodeState::NotChecked)
            state = NodeState::Up;
        m_notifier->add(withPlace(parts.join(QLatin1Char(' ')), StateText::name(state)));
    }
}

void MainWindow::showAlarms()
{
    const bool pending = m_alarms->isPending();
    m_acknowledgeAction->setEnabled(pending);
    m_acknowledgeButton->setVisible(pending);
    m_view->setFrameColor(m_alarms->frameColor());
    m_view->mapScene()->setBlinking(m_alarms->unacknowledged());
}

void MainWindow::showScreensaver(bool on)
{
    m_screens->setCurrentIndex(on ? m_screens->indexOf(m_screensaver) : 0);
    if (!on)
        m_view->setFocus(); // lost when the map was hidden
}

void MainWindow::beginWork()
{
    m_monitor->updateMap(watchedMap());
    sumUpNight();
}

void MainWindow::endWork()
{
    m_summary->hide();
    m_monitor->updateMap(watchedMap());
    m_alarms->startRecord();
}

void MainWindow::sumUpNight()
{
    m_alarms->remind();
    const QSet<int> down = m_alarms->unacknowledged();
    QStringList downNames;
    QStringList recoveredNames;
    for (const MapNode &node : m_editor->map().nodes) {
        const QString name = node.name.isEmpty() ? node.host : node.name;
        if (down.contains(node.id))
            downNames.append(name);
        else if (m_alarms->tracker().recordedFalls().contains(node.id))
            recoveredNames.append(name);
    }
    QStringList lines;
    const QString separator = QStringLiteral(", ");
    if (!downNames.isEmpty())
        lines.append(withPlace(tr("Still down"), downNames.join(separator)));
    if (!recoveredNames.isEmpty())
        lines.append(withPlace(tr("Was down"), recoveredNames.join(separator)));
    if (m_alarms->tracker().isNetworkLossRecorded())
        lines.append(tr("The network was lost"));
    m_summaryText->setText(lines.join(QLatin1Char('\n')));
    m_summary->setVisible(!lines.isEmpty());
}

void MainWindow::createMenuButton()
{
    m_menuButton->setText(QString::fromUtf8(MENU_SIGN));
    setTextPixels(m_menuButton, EDIT_TEXT_PIXELS);
    m_menuButton->setFlat(true);
    // The keys stay with the map.
    m_menuButton->setFocusPolicy(Qt::NoFocus);
    // The sign says enough with no arrow beside it.
    m_menuButton->setStyleSheet(
        QStringLiteral("QPushButton::menu-indicator { image: none; width: 0px; }"));
    m_menuButton->setMenu(m_mainMenu);
    const int side = m_menuButton->sizeHint().height();
    m_menuButton->setFixedSize(side, side);
    m_menuButton->move(MENU_BUTTON_PLACE);
    m_menuButton->raise();
    // A page comes out on top of all when it is shown.
    connect(m_pages, &QStackedWidget::currentChanged, m_menuButton, &QWidget::raise);
    m_view->setTitlePlace(MENU_BUTTON_PLACE + QPoint(side + MENU_BUTTON_GAP, side / 2));
}

void MainWindow::retranslate()
{
    m_mapListMenu->setTitle(tr("&Choose"));
    m_openAction->setText(tr("&Open"));
    m_newAction->setText(tr("&New"));
    m_editMenu->setTitle(tr("&Edit"));
    nameLockAction();
    m_lockButton->setText(tr("Lock"));
    m_acknowledgeAction->setText(tr("Acknowledge"));
    m_summaryButton->setText(tr("Close"));
    m_screensaverButton->setToolTip(tr("Screensaver"));
    // Spaces make the button wider than its text.
    m_acknowledgeButton->setText(QStringLiteral("  %1  ").arg(m_acknowledgeAction->text()));
    m_propertiesAction->setText(tr("Map &properties"));
    m_fitAction->setText(tr("&Fit"));
    m_fullScreenAction->setText(tr("F&ull screen"));
    m_quitAction->setText(tr("&Quit"));
    m_settingsAction->setText(tr("&Settings"));

    m_undoAction->setText(tr("Undo"));
    m_redoAction->setText(tr("Redo"));
    m_duplicateAction->setText(tr("Duplicate"));
    m_deleteAction->setText(tr("Delete"));
    m_largerAction->setText(tr("Larger"));
    m_smallerAction->setText(tr("Smaller"));
}

void MainWindow::listMaps()
{
    m_mapListMenu->clear();
    QStringList paths = mapFiles();
    // A map opened from elsewhere is listed while it is shown.
    if (!paths.contains(m_path) && QFileInfo(m_path).isFile())
        paths.append(m_path);
    for (const QString &path : paths) {
        // "&" alone would mark a shortcut letter.
        QAction *action = m_mapListMenu->addAction(
            mapName(path).replace(QLatin1Char('&'), QLatin1String("&&")));
        action->setCheckable(true);
        action->setChecked(path == m_path);
        connect(action, &QAction::triggered, this, [this, path] { chooseMap(path); });
    }
    m_mapListMenu->setEnabled(!paths.isEmpty());
}

void MainWindow::browseForMap()
{
    const QString path = QFileDialog::getOpenFileName(
        this, QString(), AppSettings::mapsFolder(), QLatin1String(MAP_FILE_FILTER));
    if (!path.isEmpty())
        chooseMap(path);
}

void MainWindow::chooseMap(const QString &path)
{
    if (!leaveMap())
        return;
    AppSettings::setCurrentMap(path);
    openMap(path);
}

void MainWindow::createMap()
{
    const QString name = QInputDialog::getText(this, tr("New map"), tr("Name")).trimmed();
    if (name.isEmpty())
        return;
    const QString path =
        QDir(AppSettings::mapsFolder()).filePath(name + QLatin1String(MAP_FILE_SUFFIX));
    QString error;
    if (name.contains(QRegularExpression(QLatin1String(WRONG_NAME_PATTERN))))
        error = withPlace(name, tr("wrong name"));
    else if (QFileInfo::exists(path))
        error = withPlace(name, tr("already exists"));
    else if (MapFile::write(path, NetworkMap(), error)) {
        chooseMap(path);
        if (m_path == path)
            lockMap(false); // there is all to be drawn yet
        return;
    }
    QMessageBox::warning(this, tr("New map"), error);
}

bool MainWindow::saveMap()
{
    QString error;
    m_backedUp = m_backedUp || JsonFile::backUp(m_path, error);
    if (m_backedUp && MapFile::write(m_path, m_editor->map(), error))
        error.clear();
    m_saveError = error;
    showCondition();
    return m_saveError.isEmpty();
}

bool MainWindow::leaveMap()
{
    if (m_saveError.isEmpty() || saveMap())
        return true;
    return QMessageBox::warning(this, mapName(m_path), m_saveError,
                                QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Cancel)
           == QMessageBox::Discard;
}

void MainWindow::takeEditedMap()
{
    m_monitor->updateMap(watchedMap());
    reviewAlarms(); // maintenance changes no state
    drawEditedMap();
    saveMap();
}

void MainWindow::drawEditedMap()
{
    m_view->mapScene()->updateMap(m_editor->shownMap());
    showStates();
    showTitle();
    showStats();
}

void MainWindow::showStates()
{
    MapScene *scene = m_view->mapScene();
    const QList<int> ids = scene->nodeIds();
    for (int id : ids)
        scene->setNodeState(id, m_monitor->state(id));
}

void MainWindow::showTitle()
{
    const QString name = mapName(m_path);
    // An empty field would not tell that all is well.
    m_view->setTitle(m_editor->map().nodes.isEmpty() ? withPlace(name, tr("the map is empty"))
                                                     : name);
}

void MainWindow::openCurrentMap()
{
    const QString current = AppSettings::currentMap();
    const QStringList paths = mapFiles();
    if (!current.isEmpty())
        openMap(current);
    else
        openMap(paths.isEmpty() ? AppSettings::mapsFolder() : paths.first());
}

void MainWindow::openMap(const QString &path)
{
    m_path = path;
    m_hasMap = false;
    m_backedUp = false;
    m_saveError.clear();
    NetworkMap map;
    QString error;
    const bool isFile = QFileInfo(path).isFile();
    if (!isFile)
        error = withPlace(path, tr("no map"));
    else
        m_hasMap = MapFile::read(path, map, error);
    setWindowTitle(isFile ? mapName(path) + QStringLiteral(" - NetMon") : QStringLiteral("NetMon"));

    m_editor->open(map);
    m_alarms->reset();
    m_summary->hide();
    m_monitor->setMap(watchedMap());
    m_view->setMap(map);
    showStates(); // what rests is not merely unknown
    m_status->setCounts(countStates(map, nodeStates()));
    showTitle();
    showStats();
    showCondition();
    m_message->setText(error);
    m_pages->setCurrentWidget(m_hasMap ? static_cast<QWidget *>(m_view) : m_message);
    enableEditActions();
}

void MainWindow::showCondition()
{
    QStringList lines;
    if (!m_saveError.isEmpty())
        lines.append(m_saveError);
    if (!m_monitor->error().isEmpty())
        lines.append(m_monitor->error());
    else if (!m_monitor->isOnline())
        lines.append(tr("No network"));
    if (!m_notifier->error().isEmpty())
        lines.append(m_notifier->error());
    m_banner->setText(lines.join(QLatin1Char('\n')));
    m_banner->setVisible(!lines.isEmpty());
}

void MainWindow::showStats()
{
    MapScene *scene = m_view->mapScene();
    const QList<int> ids = scene->nodeIds();
    for (int id : ids)
        scene->setNodeStats(id, m_monitor->stats(id));
}

void MainWindow::changeEvent(QEvent *event)
{
    QMainWindow::changeEvent(event);
    // The system may change it too.
    if (event->type() == QEvent::WindowStateChange)
        m_fullScreenAction->setChecked(isFullScreen());
    if (event->type() != QEvent::LanguageChange)
        return;
    retranslate();
    showCondition();
    // A message is said again in the new language; a map stays as it is.
    if (m_pages->currentWidget() == m_message)
        openMap(m_path);
}

void MainWindow::keyPressEvent(QKeyEvent *event)
{
    // Comes here when the map had nothing to cancel.
    if (event->key() == Qt::Key_Escape && isFullScreen())
        setWindowState(windowState() & ~Qt::WindowFullScreen);
    else
        QMainWindow::keyPressEvent(event);
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (!leaveMap()) {
        event->ignore();
        return;
    }
    AppSettings::setWindowGeometry(saveGeometry());
    QMainWindow::closeEvent(event);
}

} // namespace netmon
