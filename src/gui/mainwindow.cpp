#include "mainwindow.h"

#include "alarms.h"
#include "alarmsound.h"
#include "appsettings.h"
#include "dialogs.h"
#include "historydialog.h"
#include "jsonio.h"
#include "language.h"
#include "mapscene.h"
#include "mapview.h"
#include "monitor.h"
#include "networkmap.h"
#include "nodelistdialog.h"
#include "pictureshift.h"
#include "pingdialog.h"
#include "propertiesdialog.h"
#include "screenawake.h"
#include "screenkeeper.h"
#include "screensaver.h"
#include "scriptnotifier.h"
#include "syslogsender.h"
#include "settingsdialog.h"
#include "soundbutton.h"
#include "statetext.h"
#include "statusline.h"
#include "theme.h"
#include "updater.h"
#include "version.h"
#include "webserver.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCloseEvent>
#include <QCursor>
#include <QDialog>
#include <QBuffer>
#include <QDesktopServices>
#include <QDir>
#include <QEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontMetrics>
#include <QFrame>
#include <QKeyEvent>
#include <QKeySequence>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPalette>
#include <QProcess>
#include <QPushButton>
#include <QRegularExpression>
#include <QStackedWidget>
#include <QDateTime>
#include <QTime>
#include <QSysInfo>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>

namespace pingala {

namespace {

const QSize DEFAULT_WINDOW_SIZE(1280, 720);
const int MESSAGE_MARGIN = 40;
// Not allowed in the name of a file on one system or another.
const char WRONG_NAME_PATTERN[] = R"(^\.|[/\\:*?"<>|])";
// Of the menu and the properties: the map is edited on a TV.
const int EDIT_TEXT_PIXELS = 22;
const int MESSAGE_TEXT_PIXELS = 20;
const int OVERLAY_TEXT_PIXELS = 24;
const int OVERLAY_GAP = 20;
// Of the window, taken by that of the history until it is resized.
const double HISTORY_SHARE = 0.8;
const char SCREENSAVER_SIGN[] = "\u263E"; // a moon
const char MESSAGE_TIME_FORMAT[] = "HH:mm:ss";
const int SUMMARY_WIDTH = 500;
const char MENU_SIGN[] = "\u2630"; // three lines
const char HISTORY_SIGN[] = "[ H ]";
const QPoint MENU_BUTTON_PLACE(PictureShift::MAX_SHIFT, PictureShift::MAX_SHIFT);
// Between the buttons and the name of the map, and under the button of the menu.
const int MENU_BUTTON_GAP = 20;
// Around the sign of the button of the history, in all.
const int HISTORY_BUTTON_PADDING = 8;
const int STATS_INTERVAL_MS = 1000;
// The picture of the web page: no larger, and no more enlarged than this.
const QSizeF WEB_PICTURE_SIZE(1920, 1200);
const double WEB_PICTURE_SCALE = 2.0;
const double WEB_PICTURE_MARGIN = 20.0;

// The maps in the maps folder, by name.
QStringList mapFiles()
{
    return mapFilesIn(AppSettings::mapsFolder());
}

// The name of the map that is shown; that of a branch without its number.
QString mapName(const QString &path)
{
    return parseMapFileName(path).name;
}

bool isDown(NodeState state)
{
    return state == NodeState::Down || state == NodeState::LikelyDown;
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

MainWindow::MainWindow(bool drawOnly, QWidget *parent, std::unique_ptr<Pinger> pinger)
    : QMainWindow(parent)
    , m_screens(new QStackedWidget(this))
    , m_screensaver(new Screensaver)
    , m_pages(new QStackedWidget)
    , m_view(new MapView)
    , m_message(messageLabel(MESSAGE_MARGIN))
    , m_banner(messageLabel(0))
    , m_monitor(new Monitor(AppSettings::monitorConfig(),
                            pinger ? std::move(pinger) : Pinger::create(), this))
    , m_alarms(new Alarms(this))
    , m_screenKeeper(new ScreenKeeper(AppSettings::screenSchedule(), this))
    , m_screenAwake(ScreenAwake::create())
    , m_notifier(new ScriptNotifier(ScriptNotifier::GATHER_MS, this))
    , m_syslog(new SyslogSender(this))
    , m_pictureShift(new PictureShift(this))
    , m_updater(new Updater(this))
    , m_updateLabel(new QLabel)
    , m_drawOnly(drawOnly)
    , m_editor(new MapEditor(this))
    , m_status(new StatusLine)
    , m_soundButton(new SoundButton)
    , m_screensaverButton(new QPushButton)
    , m_lockButton(new QPushButton)
    , m_acknowledgeButton(new QPushButton)
    , m_summary(new QFrame)
    , m_summaryText(new QLabel)
    , m_summaryButton(new QPushButton)
    , m_menuButton(new QPushButton(m_pages))
    , m_historyButton(new QPushButton(m_pages))
{
    m_pages->addWidget(m_view);
    m_pages->addWidget(m_message);
    QWidget *content = new QWidget;
    QVBoxLayout *layout = new QVBoxLayout(content);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(m_pages, 1);
    m_screens->addWidget(content);
    m_screens->addWidget(m_screensaver);
    setCentralWidget(m_screens);
    createOverlays();
    createMenus();
    createMenuButton();

    connect(m_view, &MapView::doorClicked, this,
            [this](int id) { goToMap(doorTarget(id), false); });
    connect(m_view, &MapView::markClicked, this, &MainWindow::goToMark);
    connect(m_monitor, &Monitor::conditionChanged, this, &MainWindow::showCondition);
    connect(m_monitor, &Monitor::reported, this, &MainWindow::reviewAlarms);
    connect(m_monitor, &Monitor::heldUp, this, [this](const QDateTime &lastSeen) {
        const QList<HistoryEvent> ends = m_history.interrupt(lastSeen);
        for (const HistoryEvent &end : ends)
            writeHistory(end);
    });
    connect(m_alarms, &Alarms::pendingChanged, this, &MainWindow::showAlarms);
    connect(m_alarms, &Alarms::backgroundChanged, m_view, &MapView::setFlash);
    connect(m_alarms, &Alarms::blinked, m_view->mapScene(), &MapScene::setDim);
    connect(&m_alarms->sound(), &AlarmSound::errorChanged, this, &MainWindow::showCondition);
    m_pingPaused = AppSettings::pingPaused();
    m_view->mapScene()->setThinLinks(AppSettings::thinLinks());
    m_showAddresses = AppSettings::showAddresses();
    showAddresses();
    m_alarms->setConfig(AppSettings::alarmConfig());
    showSound();
    connect(m_screenKeeper, &ScreenKeeper::screensaverChanged, this,
            &MainWindow::showScreensaver);
    connect(m_screenKeeper, &ScreenKeeper::workBegan, this, &MainWindow::beginWork);
    connect(m_screenKeeper, &ScreenKeeper::workEnded, this, &MainWindow::endWork);
    m_notifier->setScript(m_screenKeeper->schedule().notifyScript);
    connect(m_notifier, &ScriptNotifier::errorChanged, this, &MainWindow::showCondition);
    connect(m_syslog, &SyslogSender::errorChanged, this, &MainWindow::showCondition);
    applySyslog(AppSettings::syslogSend(), AppSettings::syslogServer());
    connect(m_screenAwake.get(), &ScreenAwake::errorChanged, this, &MainWindow::showCondition);
    connect(m_pictureShift, &PictureShift::shifted, this, [this](const QPoint &shift) {
        m_view->setShift(shift);
        m_menuButton->move(MENU_BUTTON_PLACE + shift);
        m_historyButton->move(historyButtonPlace() + shift);
    });
    QTimer *statsTimer = new QTimer(this);
    connect(statsTimer, &QTimer::timeout, this, &MainWindow::showStats);
    // Settings are written in many places, dialogs too: looked at from here.
    connect(statsTimer, &QTimer::timeout, this, [this] {
        if (m_settingsLost == AppSettings::cannotWrite())
            return;
        m_settingsLost = !m_settingsLost;
        showCondition();
    });
    statsTimer->start(STATS_INTERVAL_MS);

    if (!restoreGeometry(AppSettings::windowGeometry()))
        resize(DEFAULT_WINDOW_SIZE);
    writeProgramEvent(HistoryEvent::Kind::Started);

    m_web = new WebServer([this] { return webStatus(); }, [this] { return webPicture(); }, this);
    connect(m_web, &WebServer::acknowledgeWanted, m_alarms, &Alarms::acknowledge);
    connect(m_web, &WebServer::errorChanged, this, &MainWindow::showCondition);
    // A copy that only draws stands beside the one that serves the page.
    if (!m_drawOnly)
        m_web->setConfig(AppSettings::webConfig());

    QFont dialogFont = font();
    dialogFont.setPixelSize(EDIT_TEXT_PIXELS);
    m_updater->setDialogFont(dialogFont);
    connect(m_updater, &Updater::availableChanged, this, &MainWindow::showAvailableUpdate);
    connect(m_updater, &Updater::restartAsked, this, &MainWindow::restartWith);
    m_updater->startChecking();
}

MainWindow::~MainWindow()
{
    // The steps are deleted after this window has ceased to be one, and tell
    // of it.
    disconnect(&m_editor->undoStack(), nullptr, this, nullptr);
    putDialogsAside(false); // its screensaver goes with it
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
    m_mainAction = add(QKeySequence(), [this](bool checked) { m_editor->setMain(checked); });
    m_mainAction->setCheckable(true);
    m_editMenu->addSeparator();
    m_lockAction = m_editMenu->addAction(QString(), this,
                                         [this] { lockMap(!m_editor->isLocked()); });
    m_lockAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_L));

    connect(m_editor, &MapEditor::mapEdited, this, &MainWindow::takeEditedMap);
    connect(m_editor, &MapEditor::dragged, this, &MainWindow::drawEditedMap);
    // Later: the view must be done with the mouse before a dialog or a menu opens.
    connect(m_editor, &MapEditor::propertiesWanted, this, &MainWindow::editProperties,
            Qt::QueuedConnection);
    connect(m_editor, &MapEditor::droppedOnDoor, this,
            [this](int id) {
                const int target = doorTarget(id);
                if (target >= 0)
                    moveToMap(m_set.maps().at(target).path);
            },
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
    // A branch is no root, but a mark it has can be taken off.
    const bool main = m_editor->map().isMain;
    m_mainAction->setChecked(main);
    m_mainAction->setEnabled(editable
                             && (main || parseMapFileName(m_path).branch == NO_BRANCH));
    m_lockAction->setEnabled(m_hasMap);
    m_fitAction->setEnabled(m_hasMap);
    m_renameAction->setEnabled(editable && m_shown >= 0);
}

void MainWindow::nameLockAction()
{
    m_lockAction->setText(m_editor->isLocked() ? tr("Unlock") : tr("Lock"));
}

void MainWindow::showAddresses()
{
    m_view->mapScene()->setAllAddressesShown(m_showAddresses || !m_editor->isLocked());
}

void MainWindow::lockMap(bool locked)
{
    m_editor->setLocked(locked);
    showAddresses();
    m_view->mapScene()->setUplinkLinesShown(!locked);
    m_lockButton->setVisible(!locked);
    nameLockAction();
    if (locked) {
        m_pictureShift->start();
        if (m_view->isFitted())
            m_view->fitMap(); // parts may have been moved outside
    } else {
        m_pictureShift->stop(); // the map stands still under the mouse
        m_view->hideInfo(); // the clicks are the editor's now
    }
    enableEditActions();
}

QString MainWindow::selectionText() const
{
    // A shortcut goes by the name its node has now.
    const NetworkMap map = m_set.withShortcuts(m_editor->map());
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
    if (execDialog(question) == QMessageBox::Yes)
        m_editor->removeSelected();
}

bool MainWindow::editProperties()
{
    if (!m_hasMap || m_editor->isLocked() || m_editor->selection().count() != 1)
        return false;
    // A shortcut has nothing of its own to set.
    for (int id : m_editor->selection().nodes) {
        const NetworkMap &map = m_editor->map();
        if (map.nodes.at(nodeIndex(map, id)).isShortcut())
            return false;
    }
    // The nodes of this map the dialog knows itself.
    QHash<QString, QString> taken;
    for (const MapNode &node : m_set.joined().nodes) {
        if (!node.host.isEmpty() && m_set.mapOf(node.id) != m_shown)
            taken.insert(hostKey(node.host), node.name);
    }
    PropertiesDialog dialog(m_editor, m_monitor->config(), taken, this);
    setTextPixels(&dialog, EDIT_TEXT_PIXELS);
    return execDialog(dialog) == QDialog::Accepted;
}

void MainWindow::editSettings()
{
    const QString language = AppSettings::language();
    SettingsDialog dialog(m_monitor->config(), m_alarms->config(), m_screenKeeper->schedule(),
                          language, AppSettings::confirmQuit(), m_pingPaused,
                          AppSettings::thinLinks(), m_showAddresses,
                          AppSettings::oneCopy(), AppSettings::syslogSend(),
                          AppSettings::syslogServer(), AppSettings::webConfig(), this);
    setTextPixels(&dialog, EDIT_TEXT_PIXELS);
    if (execDialog(dialog) != QDialog::Accepted)
        return;
    AppSettings::setMonitorConfig(dialog.config());
    applyAlarmConfig(dialog.alarms());
    AppSettings::setScreenSchedule(dialog.schedule());
    m_screenKeeper->setSchedule(dialog.schedule());
    keepScreenOn();
    m_notifier->setScript(dialog.schedule().notifyScript);
    AppSettings::setSyslogServer(dialog.syslogServer());
    AppSettings::setSyslogSend(dialog.syslogSend());
    applySyslog(dialog.syslogSend(), dialog.syslogServer());
    AppSettings::setWebConfig(dialog.web());
    if (!m_drawOnly)
        m_web->setConfig(dialog.web());
    m_pingPaused = dialog.pingPaused();
    AppSettings::setPingPaused(m_pingPaused);
    m_monitor->setConfig(dialog.config(), watchedMap());
    showCondition();
    AppSettings::setConfirmQuit(dialog.confirmQuit());
    AppSettings::setOneCopy(dialog.oneCopy());
    AppSettings::setThinLinks(dialog.thinLinks());
    m_view->mapScene()->setThinLinks(dialog.thinLinks());
    m_showAddresses = dialog.showAddresses();
    AppSettings::setShowAddresses(m_showAddresses);
    showAddresses();
    if (dialog.language() != language) {
        AppSettings::setLanguage(dialog.language());
        installLanguage();
    }
}

QString MainWindow::aboutTitle()
{
    return tr("About %1").arg(QCoreApplication::applicationName());
}

void MainWindow::showAbout()
{
    QString text = QStringLiteral("<h3>%1 %2</h3>")
                       .arg(QCoreApplication::applicationName(), QLatin1String(appVersion()));
    const QString buildDate = QLatin1String(appBuildDate());
    if (!buildDate.isEmpty())
        text += QStringLiteral("<p>%1: %2</p>").arg(tr("Build date"), buildDate);
    text += QStringLiteral("<p>%1.</p><p>%2: GPL-3.0-or-later</p>")
                .arg(tr("A network map that stays on the screen and pings its nodes"),
                     tr("License"));
    QDialog box(this);
    box.setWindowTitle(aboutTitle());
    QLabel *label = new QLabel(text);
    label->setTextFormat(Qt::RichText);
    label->setWordWrap(true);
    // The check on the left, apart from the button that closes the window.
    QPushButton *check = new QPushButton(Updater::checkNowTitle());
    QPushButton *ok = new QPushButton(tr("OK"));
    ok->setDefault(true);
    QHBoxLayout *buttons = new QHBoxLayout;
    buttons->addWidget(check);
    buttons->addStretch();
    buttons->addWidget(ok);
    QVBoxLayout *layout = new QVBoxLayout(&box);
    layout->addWidget(label);
    layout->addLayout(buttons);
    bool checkAsked = false;
    connect(check, &QPushButton::clicked, &box, [&box, &checkAsked] {
        checkAsked = true;
        box.accept();
    });
    connect(ok, &QPushButton::clicked, &box, &QDialog::accept);
    setTextPixels(&box, EDIT_TEXT_PIXELS);
    execDialog(box);
    if (checkAsked)
        m_updater->checkNow(this);
}

void MainWindow::showHelp()
{
    const QString path = AppSettings::helpFile(currentLanguage());
    if (QFileInfo(path).isFile() && QDesktopServices::openUrl(QUrl::fromLocalFile(path)))
        return;
    QMessageBox box(QMessageBox::Warning, m_helpAction->text().remove(QLatin1Char('&')),
                    tr("Cannot open the help") + QStringLiteral(": ")
                        + QDir::toNativeSeparators(path),
                    QMessageBox::Ok, this);
    setTextPixels(&box, EDIT_TEXT_PIXELS);
    execDialog(box);
}

void MainWindow::showAvailableUpdate()
{
    const QString version = m_updater->available();
    m_updateLabel->setText(version.isEmpty() ? QString()
                                             : tr("Version %1 is available").arg(version));
    m_updateLabel->setVisible(!version.isEmpty());
}

void MainWindow::restartWith(const QString &program)
{
    // Closing the window would end the program before it is known whether
    // the new build starts.
    const bool quitOnLast = QGuiApplication::quitOnLastWindowClosed();
    QGuiApplication::setQuitOnLastWindowClosed(false);
    const bool fullScreen = isFullScreen();
    m_restarting = true;
    const bool closed = close();
    m_restarting = false;
    if (!closed) {
        QGuiApplication::setQuitOnLastWindowClosed(quitOnLast);
        return;
    }
    QStringList arguments{QLatin1String("--") + QLatin1String(RESTARTED_OPTION)};
    if (fullScreen)
        arguments.append(QStringLiteral("--fullscreen"));
    if (m_drawOnly)
        arguments.append(QStringLiteral("--draw"));
    if (QProcess::startDetached(program, arguments)) {
        QCoreApplication::quit();
        return;
    }
    QGuiApplication::setQuitOnLastWindowClosed(quitOnLast);
    show();
    writeProgramEvent(HistoryEvent::Kind::Started); // its stop was written
    QMessageBox box(QMessageBox::Warning, Updater::checkNowTitle(),
                    Updater::cannotStartText(program), QMessageBox::Ok, this);
    setTextPixels(&box, EDIT_TEXT_PIXELS);
    execDialog(box);
}

void MainWindow::showHistory(const std::optional<HistoryPlace> &node)
{
    HistoryDialog dialog(AppSettings::historyFolder(), this, node);
    setTextPixels(&dialog, EDIT_TEXT_PIXELS);
    // The size of the first time; what was kept takes its place.
    dialog.resize(size() * HISTORY_SHARE);
    dialog.restoreLayout(AppSettings::historyLayout());
    execDialog(dialog);
    AppSettings::setHistoryLayout(dialog.layout());
}

void MainWindow::applyAlarmConfig(const AlarmConfig &config)
{
    AppSettings::setAlarmConfig(config);
    m_alarms->setConfig(config);
    showSound();
}

void MainWindow::showSoundMenu()
{
    AlarmConfig config = m_alarms->config();
    QMenu menu;
    setTextPixels(&menu, EDIT_TEXT_PIXELS);
    QActionGroup outputGroup(&menu);
    const QList<SoundOutput> outputs = AlarmSound::outputs(config.soundDevice);
    for (const SoundOutput &output : outputs) {
        QAction *action = menu.addAction(output.name);
        action->setCheckable(true);
        action->setChecked(output.id == config.soundDevice);
        action->setData(output.id);
        outputGroup.addAction(action);
    }
    const QAction *chosen =
        menu.exec(m_soundButton->mapToGlobal(QPoint(0, m_soundButton->height())));
    if (!chosen)
        return;
    config.soundDevice = chosen->data().toString();
    applyAlarmConfig(config);
}

void MainWindow::showSound()
{
    m_soundButton->setMuted(!m_alarms->config().sound);
}

NetworkMap MainWindow::watchedMap() const
{
    if (m_pingPaused || m_drawOnly) {
        NetworkMap silent = m_set.joined();
        for (MapNode &node : silent.nodes)
            node.host.clear();
        return silent;
    }
    const bool rests =
        !m_screenKeeper->isWorkTime() && m_screenKeeper->schedule().onlyRoundTheClock;
    return rests ? restingMap(m_set.joined()) : m_set.joined();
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
    for (const MapNode &node : m_editor->map().nodes) {
        if (nodes.contains(node.id) && canBeMarked(node))
            marks.nodes.insert(node.id);
    }
    if (marks.nodes.isEmpty())
        return marks;
    marks.maintenance = menu.addAction(haveFlag(marks.nodes, &MapNode::maintenance)
                                           ? tr("End maintenance")
                                           : tr("Start maintenance"));
    marks.noAlarm = menu.addAction(tr("No alarm"));
    marks.noAlarm->setCheckable(true);
    marks.noAlarm->setChecked(haveFlag(marks.nodes, &MapNode::noAlarm));
    marks.roundTheClock = menu.addAction(tr("Always"));
    marks.roundTheClock->setCheckable(true);
    marks.roundTheClock->setChecked(haveFlag(marks.nodes, &MapNode::roundTheClock));
    return marks;
}

void MainWindow::applyMark(const NodeMarks &marks, const QAction *chosen)
{
    if (!chosen)
        return;
    if (chosen == marks.maintenance)
        m_editor->setFlag(marks.nodes, &MapNode::maintenance,
                          !haveFlag(marks.nodes, &MapNode::maintenance));
    else if (chosen == marks.noAlarm)
        m_editor->setFlag(marks.nodes, &MapNode::noAlarm, chosen->isChecked());
    else if (chosen == marks.roundTheClock)
        m_editor->setFlag(marks.nodes, &MapNode::roundTheClock, chosen->isChecked());
}

void MainWindow::showLockedMenu(const QPointF &position)
{
    QMenu menu(this);
    setTextPixels(&menu, EDIT_TEXT_PIXELS);
    m_editor->selectForMenu(position, 1 / m_view->currentScale());
    const QSet<int> nodes = m_editor->selection().nodes;
    NodeMarks marks;
    QAction *door = nullptr;
    QAction *ping = nullptr;
    QAction *history = nullptr;
    QAction *original = nullptr;
    QAction *webPage = nullptr;
    if (nodes.isEmpty()) {
        m_editor->endMenu(false); // nothing can be done with the rest
    } else {
        door = addDoor(menu, nodes);
        original = addOriginal(menu, nodes);
        ping = addPing(menu, nodes);
        webPage = addWebPage(menu, nodes);
        history = addNodeHistory(menu, nodes);
        marks = addMarks(menu, nodes);
        menu.addSeparator();
    }
    menu.addActions({m_lockAction, m_fitAction});
    const QAction *chosen = menu.exec(QCursor::pos());
    m_editor->endMenu(false); // nothing stays selected
    if (chosen && chosen == door)
        goToMap(doorTarget(*nodes.constBegin()), false);
    else if (chosen && chosen == original)
        goToOriginal(*nodes.constBegin());
    else if (chosen && chosen == ping)
        showPing(*nodes.constBegin());
    else if (chosen && chosen == webPage)
        openWebPage(*nodes.constBegin());
    else if (chosen && chosen == history)
        showNodeHistory(*nodes.constBegin());
    applyMark(marks, chosen);
}

void MainWindow::showMenu(const QPointF &position)
{
    const int mark = m_view->mapScene()->markAt(position);
    if (mark >= 0) {
        showMarkMenu(mark);
        return;
    }
    if (m_editor->isLocked()) {
        showLockedMenu(position);
        return;
    }

    QMenu menu(this);
    setTextPixels(&menu, EDIT_TEXT_PIXELS);
    m_editor->selectForMenu(position, 1 / m_view->currentScale());
    const MapSelection &selection = m_editor->selection();
    const bool single = selection.count() == 1;

    QAction *door = nullptr;
    QAction *edit = nullptr;
    QAction *link = nullptr;
    QAction *makeBranch = nullptr;
    QAction *makeShortcut = nullptr;
    QAction *makeMap = nullptr;
    QAction *straighten = nullptr;
    QAction *ping = nullptr;
    QAction *webPage = nullptr;
    QAction *history = nullptr;
    NodeMarks marks;
    QAction *duplicate = nullptr;
    QAction *remove = nullptr;
    QAction *addNode = nullptr;
    QAction *addBranch = nullptr;
    QAction *addArea = nullptr;
    door = addDoor(menu, selection.nodes);
    const bool shortcut =
        single && !selection.nodes.isEmpty()
        && m_editor->map()
               .nodes.at(nodeIndex(m_editor->map(), *selection.nodes.constBegin()))
               .isShortcut();
    QAction *original = addOriginal(menu, selection.nodes);
    if (single && !shortcut)
        edit = menu.addAction(tr("Edit"));
    if (single && !shortcut && !selection.nodes.isEmpty()) {
        link = menu.addAction(tr("Link"));
        link->setEnabled(m_editor->map().nodes.size() > 1);
        if (canLeadToBranch(m_editor->map(), *selection.nodes.constBegin()))
            makeBranch = menu.addAction(tr("Make a branch"));
        if (canHaveShortcut(m_editor->map(), *selection.nodes.constBegin()))
            makeShortcut = menu.addAction(tr("Make shortcut"));
    }
    if (single && !selection.areas.isEmpty()
        && canSplitArea(m_editor->map(), *selection.areas.constBegin()))
        makeMap = menu.addAction(tr("Make a map"));
    const int bentLink =
        single && !selection.links.isEmpty() ? *selection.links.constBegin() : -1;
    if (bentLink >= 0 && !m_editor->map().links.at(bentLink).bends.isEmpty())
        straighten = menu.addAction(tr("Straighten"));
    if (!selection.nodes.isEmpty()) {
        if (single) {
            ping = addPing(menu, selection.nodes);
            webPage = addWebPage(menu, selection.nodes);
            history = addNodeHistory(menu, selection.nodes);
        }
        marks = addMarks(menu, selection.nodes);
    }
    QHash<const QAction *, std::pair<int, int>> markTargets;
    if (single && !selection.nodes.isEmpty())
        addMarkTargets(menu, *selection.nodes.constBegin(), markTargets);
    QHash<const QAction *, QString> moves;
    const MapSelection movable = movableParts(m_editor->map(), selection);
    if (!movable.isEmpty()) {
        const QStringList targets = moveTargets(movable.nodes);
        if (!targets.isEmpty()) {
            QMenu *maps = menu.addMenu(tr("Move to map"));
            setTextPixels(maps, EDIT_TEXT_PIXELS);
            for (const QString &target : targets)
                moves.insert(maps->addAction(mapName(target)), target);
        }
    }
    // A link is copied only together with its nodes.
    if (hasCopyable(m_editor->map(), selection))
        duplicate = menu.addAction(tr("Duplicate"));
    if (!selection.isEmpty())
        remove = menu.addAction(tr("Delete"));
    // In an area too: nodes stand there.
    if (selection.nodes.isEmpty() && selection.links.isEmpty()) {
        menu.addSeparator();
        addNode = menu.addAction(tr("New node"));
    }
    if (selection.isEmpty()) {
        addBranch = menu.addAction(tr("New branch"));
        addArea = menu.addAction(tr("New area"));
        menu.addSeparator();
        menu.addActions({m_undoAction, m_redoAction});
        menu.addSeparator();
        menu.addActions({m_lockAction, m_fitAction});
    }

    const QAction *chosen = menu.exec(QCursor::pos());
    // Copied: going to another map ends the menu.
    const QSet<int> nodes = selection.nodes;
    const QSet<int> areas = selection.areas;
    if (chosen && chosen == door) {
        m_editor->endMenu(false);
        goToMap(doorTarget(*nodes.constBegin()), false);
        return;
    }
    if (chosen && chosen == original) {
        m_editor->endMenu(false);
        goToOriginal(*nodes.constBegin());
        return;
    }
    if (chosen && chosen == edit) {
        editProperties();
    } else if (chosen && chosen == link) {
        m_editor->startLink();
    } else if (chosen && chosen == makeShortcut) {
        m_editor->makeShortcut(*nodes.constBegin());
    } else if (chosen && chosen == makeMap) {
        makeAreaMap(*areas.constBegin());
    } else if (chosen && chosen == straighten) {
        m_editor->straightenLink(bentLink);
    } else if (chosen && chosen == ping) {
        showPing(*nodes.constBegin());
    } else if (chosen && chosen == webPage) {
        openWebPage(*nodes.constBegin());
    } else if (chosen && chosen == history) {
        showNodeHistory(*nodes.constBegin());
    } else if (markTargets.contains(chosen)) {
        const auto target = markTargets.value(chosen);
        linkByMark(*nodes.constBegin(), target.first, target.second);
    } else if (moves.contains(chosen)) {
        moveToMap(moves.value(chosen));
    } else if (chosen && chosen == duplicate) {
        m_editor->copySelected();
    } else if (chosen && chosen == remove) {
        removeSelected();
    } else if (chosen && chosen == addBranch) {
        createBranch(NO_NODE);
    } else if (chosen && chosen == makeBranch) {
        createBranch(*nodes.constBegin());
    } else if (chosen && (chosen == addNode || chosen == addArea)) {
        if (chosen == addNode)
            m_editor->addNodeAtMenu();
        else
            m_editor->addAreaAtMenu();
        // Given up before it has got its properties.
        if (!editProperties())
            m_editor->undo();
    }
    applyMark(marks, chosen);
    m_editor->endMenu(chosen != nullptr);
}

void MainWindow::createMenus()
{
    m_mainMenu = new QMenu(this);
    m_mapListMenu = m_mainMenu->addMenu(QString());
    connect(m_mainMenu, &QMenu::aboutToShow, this, &MainWindow::listMaps);
    // Any file; the list above has the maps of the maps folder only.
    m_openAction = m_mainMenu->addAction(QString(), this, &MainWindow::browseForMap);
    m_openAction->setShortcut(QKeySequence(QKeySequence::Open));
    m_newAction = m_mainMenu->addAction(QString(), this, &MainWindow::createMap);
    m_newAction->setShortcut(QKeySequence(QKeySequence::New));
    m_renameAction = m_mainMenu->addAction(QString(), this, &MainWindow::renameMap);
    m_reloadAction = m_mainMenu->addAction(QString(), this, &MainWindow::reloadMaps);
    m_reloadAction->setShortcut(QKeySequence(Qt::Key_F5));
    m_mainMenu->addSeparator();
    // Not in the main menu: it has its keys, the name of the map and the menu of the map.
    m_fitAction = new QAction(this);
    connect(m_fitAction, &QAction::triggered, m_view, &MapView::fitMap);
    m_fitAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_F));
    // On the monitor the window is on; the geometry of the window keeps both
    // for the next start.
    m_fullScreenAction = m_mainMenu->addAction(QString(), this, [this] {
        setWindowState(windowState() ^ Qt::WindowFullScreen);
    });
    m_fullScreenAction->setCheckable(true);
    m_fullScreenAction->setShortcut(QKeySequence(Qt::Key_F11));
    m_mainMenu->addSeparator();
    // Its key; the button over the map is named after it.
    m_acknowledgeAction = new QAction(this);
    connect(m_acknowledgeAction, &QAction::triggered, m_alarms, &Alarms::acknowledge);
    m_acknowledgeAction->setShortcut(QKeySequence(Qt::Key_Space));
    m_acknowledgeAction->setEnabled(false);
    addActions({m_fitAction, m_acknowledgeAction});
    m_findAction = m_mainMenu->addAction(QString(), this, &MainWindow::findNode);
    // Ctrl+F is Fit.
    m_findAction->setShortcut(QKeySequence(Qt::Key_F3));
    m_historyAction = m_mainMenu->addAction(QString(), this, [this] { showHistory(); });
    m_settingsAction = m_mainMenu->addAction(QString(), this, &MainWindow::editSettings);
    m_mainMenu->addSeparator();
    m_helpAction = m_mainMenu->addAction(QString(), this, &MainWindow::showHelp);
    m_helpAction->setShortcut(QKeySequence(QKeySequence::HelpContents));
    m_aboutAction = m_mainMenu->addAction(QString(), this, &MainWindow::showAbout);
    m_quitAction = m_mainMenu->addAction(QString(), this, &QWidget::close);
    m_quitAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Q));

    createEditMenu();
    m_mainMenu->insertMenu(m_fullScreenAction, m_editMenu);
    m_mainMenu->insertSeparator(m_fullScreenAction);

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
    // Later: the view must be done with the mouse before a dialog opens.
    connect(m_status, &StatusLine::problemsWanted, this, &MainWindow::showProblems,
            Qt::QueuedConnection);
    m_screensaverButton->setText(QString::fromUtf8(SCREENSAVER_SIGN));
    setTextPixels(m_screensaverButton, OVERLAY_TEXT_PIXELS);
    m_screensaverButton->setFlat(true);
    m_screensaverButton->setFocusPolicy(Qt::NoFocus);
    const int side = m_screensaverButton->sizeHint().height();
    m_screensaverButton->setFixedSize(side, side);
    connect(m_screensaverButton, &QPushButton::clicked, m_screenKeeper,
            &ScreenKeeper::startScreensaver);
    setTextPixels(m_soundButton, OVERLAY_TEXT_PIXELS);
    m_soundButton->setFocusPolicy(Qt::NoFocus);
    m_soundButton->setFixedSize(side, side);
    connect(m_soundButton, &QPushButton::clicked, this, [this] {
        AlarmConfig config = m_alarms->config();
        config.sound = !config.sound;
        applyAlarmConfig(config);
    });
    m_soundButton->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_soundButton, &QWidget::customContextMenuRequested, this,
            &MainWindow::showSoundMenu);
    QWidget *corner = new QWidget;
    QHBoxLayout *layout = new QHBoxLayout(corner);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(OVERLAY_GAP);
    layout->addWidget(m_status);
    layout->addWidget(m_soundButton);
    layout->addWidget(m_screensaverButton);
    layout->addWidget(m_lockButton);
    m_view->addOverlay(corner, Qt::AlignTop | Qt::AlignRight);
    m_view->addOverlay(m_acknowledgeButton, Qt::AlignBottom | Qt::AlignHCenter);
    // Over the map, which does not move when it comes.
    setTextPixels(m_banner, OVERLAY_TEXT_PIXELS);
    m_banner->hide();
    m_view->addOverlay(m_banner, Qt::AlignTop | Qt::AlignHCenter);
    // Asks nothing: the update itself is in About.
    setTextPixels(m_updateLabel, MESSAGE_TEXT_PIXELS);
    m_updateLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_updateLabel->hide();
    m_view->addOverlay(m_updateLabel, Qt::AlignBottom | Qt::AlignLeft);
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
    for (const MapNode &node : m_set.joined().nodes)
        states.insert(node.id, m_monitor->state(node.id));
    return states;
}

void MainWindow::reviewAlarms()
{
    reviewStates();
    // Later: this may run inside a step of the editor, and another map must
    // not be opened before the step is saved and done with.
    QMetaObject::invokeMethod(this, &MainWindow::followFalls, Qt::QueuedConnection);
}

void MainWindow::reviewStates()
{
    const QHash<int, NodeState> states = nodeStates();
    // What rests gives no alarm, and nothing is to be known of it.
    m_alarms->update(watchedMap(), states, m_monitor->isOnline());
    m_status->setCounts(countStates(m_set.joined(), states));
    if (!m_screenKeeper->isWorkTime() || m_screenKeeper->schedule().notifyAtWork)
        notifyOfNodes(states);
    recordHistory(states);
    showStates();
}

QHash<int, HistoryPlace> MainWindow::historyPlaces() const
{
    QHash<int, HistoryPlace> places;
    const QList<SetMap> &maps = m_set.maps();
    for (int i = 0; i < int(maps.size()); ++i) {
        const SetMap &setMap = maps.at(i);
        for (auto it = setMap.ids.cbegin(); it != setMap.ids.cend(); ++it) {
            // A pill and the way back of its branch are one node: it is
            // where it is drawn.
            if (m_set.mapOf(it.value()) != i)
                continue;
            const int index = nodeIndex(setMap.map, it.key());
            if (index < 0)
                continue;
            const MapNode &node = setMap.map.nodes.at(index);
            if (node.isShortcut())
                continue;
            places.insert(it.value(), HistoryPlace{setMap.fileName.name, node.name, node.host});
        }
    }
    return places;
}

void MainWindow::applySyslog(bool send, const QString &server)
{
    m_syslog->setServer(send ? server : QString());
}

void MainWindow::recordHistory(const QHash<int, NodeState> &states)
{
    QHash<int, StateReason> reasons;
    for (auto it = states.cbegin(); it != states.cend(); ++it)
        reasons.insert(it.key(), m_monitor->reason(it.key()));
    const QList<HistoryEvent> changes =
        m_history.update(states, historyPlaces(), QDateTime::currentDateTime(), reasons);
    for (const HistoryEvent &change : changes)
        writeHistory(change);
}

void MainWindow::writeHistory(const HistoryEvent &event)
{
    // What another copy writes must not be broken by one that watches nothing.
    if (m_drawOnly)
        return;
    if (m_syslogFilter.passes(event))
        m_syslog->send(syslogMessage(event, QSysInfo::machineHostName()));
    QString error;
    if (HistoryFiles::append(AppSettings::historyFolder(), event, error))
        error.clear();
    if (error == m_historyError)
        return;
    m_historyError = error;
    showCondition();
}

void MainWindow::writeProgramEvent(HistoryEvent::Kind kind)
{
    HistoryEvent event;
    event.time = QDateTime::currentDateTime();
    event.kind = kind;
    writeHistory(event);
}

void MainWindow::followFalls()
{
    // Not under the hands of the user, nor away from a map not saved.
    if (m_shown < 0 || !m_editor->isLocked() || !m_saveError.isEmpty()
        || QApplication::activeModalWidget() || QApplication::activePopupWidget())
        return;
    const QSet<int> &fallen = m_alarms->tracker().newlyFallen();
    int target = -1;
    for (int id : fallen) {
        const int index = m_set.mapOf(id);
        // What falls in the map shown is seen already.
        if (index == m_shown)
            return;
        target = std::max(target, index);
    }
    if (target >= 0)
        goToMap(target, target > 0);
    else if (m_autoShown && !isDownIn(m_shown))
        goToMap(0, false);
}

bool MainWindow::isDownIn(int index) const
{
    if (index <= 0)
        return false;
    const SetMap &shown = m_set.maps().at(index);
    const QList<int> ids = m_set.behind(shown.parent, shown.door);
    return std::any_of(ids.cbegin(), ids.cend(),
                       [this](int id) { return isDown(m_monitor->state(id)); });
}

void MainWindow::notifyOfNodes(const QHash<int, NodeState> &states)
{
    const QSet<int> changed =
        m_alarms->tracker().newlyFallen() + m_alarms->tracker().newlyRisen();
    const QString time = QTime::currentTime().toString(QLatin1String(MESSAGE_TIME_FORMAT));
    for (const MapNode &node : m_set.joined().nodes) {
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
    m_view->mapScene()->setBlinking(shownOf(m_alarms->unacknowledged()));
}

QSet<int> MainWindow::shownOf(const QSet<int> &joinedIds) const
{
    QSet<int> ids;
    for (const MapNode &node : m_editor->map().nodes) {
        const QList<int> behind = m_set.behind(m_shown, node.id);
        const bool has =
            joinedIds.contains(m_set.joinedId(m_shown, node.id))
            || std::any_of(behind.cbegin(), behind.cend(),
                           [&joinedIds](int id) { return joinedIds.contains(id); });
        if (has)
            ids.insert(node.id);
    }
    return ids;
}

void MainWindow::showScreensaver(bool on)
{
    m_screens->setCurrentIndex(on ? m_screens->indexOf(m_screensaver) : 0);
    m_alarms->sound().setSilent(on);
    putDialogsAside(on); // they would stay over the screensaver
    if (!on)
        m_view->setFocus(); // lost when the map was hidden
}

void MainWindow::keepScreenOn()
{
    m_screenAwake->setOn(isFullScreen() && m_screenKeeper->isWorkTime()
                         && m_screenKeeper->schedule().keepScreenOn);
}

void MainWindow::beginWork()
{
    keepScreenOn();
    m_monitor->updateMap(watchedMap());
    sumUpNight();
}

void MainWindow::endWork()
{
    keepScreenOn();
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
    for (const MapNode &node : m_set.joined().nodes) {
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
    m_historyButton->setText(QLatin1String(HISTORY_SIGN));
    // The sign says enough with no arrow beside it.
    m_menuButton->setStyleSheet(
        QStringLiteral("QPushButton::menu-indicator { image: none; width: 0px; }"));
    m_menuButton->setMenu(m_mainMenu);
    setTextPixels(m_menuButton, EDIT_TEXT_PIXELS);
    const int side = m_menuButton->sizeHint().height();
    for (QPushButton *button : {m_menuButton, m_historyButton}) {
        setTextPixels(button, EDIT_TEXT_PIXELS);
        button->setFlat(true);
        // The keys stay with the map.
        button->setFocusPolicy(Qt::NoFocus);
        button->setFixedSize(side, side);
        button->raise();
        // A page comes out on top of all when it is shown.
        connect(m_pages, &QStackedWidget::currentChanged, button, &QWidget::raise);
    }
    QFont bold = m_historyButton->font();
    bold.setBold(true);
    m_historyButton->setFont(bold);
    const int width =
        QFontMetrics(bold).horizontalAdvance(m_historyButton->text()) + HISTORY_BUTTON_PADDING;
    m_historyButton->setFixedWidth(width);
    m_menuButton->move(MENU_BUTTON_PLACE);
    m_historyButton->move(historyButtonPlace());
    connect(m_historyButton, &QPushButton::clicked, this, [this] { showHistory(); });
    m_view->setTitlePlace(historyButtonPlace() + QPoint(width + MENU_BUTTON_GAP, side / 2));
    m_view->setUplinkPlace(MENU_BUTTON_PLACE + QPoint(0, side + MENU_BUTTON_GAP));
}

QPoint MainWindow::historyButtonPlace() const
{
    return MENU_BUTTON_PLACE + QPoint(m_menuButton->width(), 0);
}

void MainWindow::retranslate()
{
    m_mapListMenu->setTitle(tr("&Choose"));
    m_openAction->setText(tr("&Open"));
    m_newAction->setText(tr("&New"));
    m_renameAction->setText(tr("&Rename"));
    m_reloadAction->setText(tr("Re&load maps"));
    m_editMenu->setTitle(tr("&Edit"));
    nameLockAction();
    m_lockButton->setText(tr("Lock"));
    m_acknowledgeAction->setText(tr("Acknowledge"));
    m_summaryButton->setText(tr("Close"));
    m_screensaverButton->setToolTip(tr("Screensaver"));
    m_historyButton->setToolTip(tr("History"));
    m_soundButton->setToolTip(tr("Sound"));
    // Spaces make the button wider than its text.
    m_acknowledgeButton->setText(QStringLiteral("  %1  ").arg(m_acknowledgeAction->text()));
    m_fitAction->setText(tr("&Fit"));
    m_fullScreenAction->setText(tr("F&ull screen"));
    m_quitAction->setText(tr("&Quit"));
    m_settingsAction->setText(tr("&Settings"));
    m_findAction->setText(tr("Fi&nd"));
    m_historyAction->setText(tr("&History"));
    m_helpAction->setText(tr("Hel&p"));
    m_aboutAction->setText(aboutTitle());

    m_undoAction->setText(tr("Undo"));
    m_redoAction->setText(tr("Redo"));
    m_duplicateAction->setText(tr("Duplicate"));
    m_deleteAction->setText(tr("Delete"));
    m_largerAction->setText(tr("Larger"));
    m_smallerAction->setText(tr("Smaller"));
    m_mainAction->setText(tr("Main"));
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
    QFileDialog dialog(this, QString(), AppSettings::mapsFolder(),
                       QLatin1String(MAP_FILE_FILTER));
    dialog.setFileMode(QFileDialog::ExistingFile);
    if (execDialog(dialog) == QDialog::Accepted)
        chooseMap(dialog.selectedFiles().constFirst());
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
    const QString path = createMapFile(tr("New map"), NO_BRANCH);
    if (path.isEmpty())
        return;
    chooseMap(path);
    if (m_path == path)
        lockMap(false); // there is all to be drawn yet
}

QString MainWindow::createMapFile(const QString &title, int number, QString name)
{
    const bool isBranch = number != NO_BRANCH;
    // A branch stands beside the map leading to it.
    const QString folder =
        isBranch ? QFileInfo(m_path).absolutePath() : AppSettings::mapsFolder();
    NetworkMap map;
    if (isBranch) {
        MapNode back;
        back.kind = NodeKind::Uplink;
        back.name = mapName(m_path);
        addNode(map, back);
    }
    while (true) {
        name = askLine(this, title, tr("Name"), name);
        if (name.isEmpty())
            return QString();
        const QString path = QDir(folder).absoluteFilePath(
            isBranch ? branchFileName(number, name) : name + QLatin1String(MAP_FILE_SUFFIX));
        QString error = nameError(name, path, QString());
        // "5.Office" would be read as the branch 5.
        if (error.isEmpty() && !isBranch && parseMapFileName(path).branch != NO_BRANCH)
            error = withPlace(name, tr("wrong name"));
        // Two maps of one name could not be told apart, whatever their numbers.
        const QStringList others = mapFilesIn(folder);
        for (const QString &other : others) {
            if (error.isEmpty() && mapName(other).compare(name, Qt::CaseInsensitive) == 0)
                error = withPlace(name, tr("already exists"));
        }
        if (error.isEmpty() && MapFile::write(path, map, error))
            return path;
        warn(this, title, error);
    }
}

QString MainWindow::nameError(const QString &name, const QString &path, const QString &own)
{
    if (name.contains(QRegularExpression(QLatin1String(WRONG_NAME_PATTERN))))
        return withPlace(name, tr("wrong name"));
    // The same file with its letters in another case, where the system does
    // not tell them apart, is no other one.
    const QString existing = QFileInfo(path).canonicalFilePath();
    if (!existing.isEmpty() && existing != QFileInfo(own).canonicalFilePath())
        return withPlace(name, tr("already exists"));
    return QString();
}

void MainWindow::renameMap()
{
    if (!m_hasMap || m_editor->isLocked() || m_shown < 0 || !leaveMap())
        return;
    const QString title = tr("Rename");
    const QString oldName = mapName(m_path);
    const QString name = askLine(this, title, tr("Name"), oldName);
    if (name.isEmpty() || name == oldName)
        return;
    const QString oldPath = m_path;
    const QDir folder = QFileInfo(oldPath).absoluteDir();
    MapRename rename;
    rename.from = oldName;
    rename.to = name;
    // A branch takes the first number not taken, its own counted as free.
    rename.branch = m_set.maps().at(m_shown).fileName.branch;
    if (rename.branch != NO_BRANCH)
        rename.newBranch = nextBranchNumber(folder.absolutePath(), rename.branch);
    const QString path = folder.absoluteFilePath(renamedMapFileName(oldPath, rename));
    QString error = nameError(name, path, oldPath);
    const auto backUpFile = [this](const QString &file, QString &reason) {
        return backUp(file, reason);
    };
    if (!error.isEmpty() || !renameMapFile(oldPath, path, rename, m_set.maps(), backUpFile,
                                              error)) {
        warn(this, title, error);
        return;
    }
    if (AppSettings::currentMap() == oldPath)
        AppSettings::setCurrentMap(path);
    m_backedUp.remove(oldPath);
    // Copied: the set is read anew.
    const QString top = m_shown == 0 ? path : m_set.maps().first().path;
    openMap(path, top);
}

void MainWindow::createBranch(int node)
{
    if (m_shown < 0 || !leaveMap())
        return;
    const int index = nodeIndex(m_editor->map(), node);
    if (node != NO_NODE && index < 0)
        return; // it went with the changes discarded
    const QString title = index < 0 ? tr("New branch") : tr("Make a branch");
    const int number = nextBranchNumber(QFileInfo(m_path).absolutePath());
    const QString path = createMapFile(
        title, number, index < 0 ? QString() : m_editor->map().nodes.at(index).name);
    if (path.isEmpty())
        return;
    // The map at the top of the set becomes a main one.
    const bool isTop = m_set.maps().at(m_shown).parent < 0;
    const QString name = parseMapFileName(path).name;
    if (index < 0)
        node = m_editor->addBranchAtMenu(number, name, isTop);
    else
        m_editor->makeBranch(node, number, name, isTop);
    const int branch = m_set.branchAt(m_shown, node);
    if (m_saveError.isEmpty() && branch >= 0) {
        goToMap(branch, false);
        return;
    }
    // Nothing is left of a branch that no saved map leads to.
    const QString error =
        m_saveError.isEmpty() ? m_set.problems().join(QLatin1Char('\n')) : m_saveError;
    m_editor->takeBack();
    QFile::remove(path);
    warn(this, title, error);
}

QStringList MainWindow::moveTargets(const QSet<int> &nodes) const
{
    QStringList targets;
    const QList<SetMap> &maps = m_set.maps();
    for (int i = 0; i < int(maps.size()); ++i) {
        bool behind = false;
        for (int k = i; maps.at(k).parent >= 0; k = maps.at(k).parent)
            behind = behind || (maps.at(k).parent == m_shown && nodes.contains(maps.at(k).door));
        if (i != m_shown && !behind)
            targets.append(maps.at(i).path);
    }
    return targets;
}

void MainWindow::moveToMap(const QString &path)
{
    if (m_shown < 0 || !leaveMap())
        return;
    const MapSelection parts = movableParts(m_editor->map(), m_editor->selection());
    if (parts.isEmpty())
        return; // it went with the changes discarded
    const QString title = tr("Move to map");
    // Read anew: what was written there meanwhile is kept.
    NetworkMap target;
    QString error;
    if (!MapFile::read(path, target, error)) {
        warn(this, title, error);
        return;
    }
    const NetworkMap before = target;
    NetworkMap left = m_editor->map();
    const int toBranch = parseMapFileName(path).branch;
    const int cut = transferParts(left, target, parts, MapEditor::GRID_STEP,
                                  parseMapFileName(m_path).branch, toBranch)
                        .cutLinks;
    if (!confirmCut(title, tr("Move %1?").arg(selectionText()), cut))
        return;
    // The other map first: a node may be in both for a moment, never in none.
    bool written = keepOutsideChange(error) && backUp(m_path, error) && backUp(path, error)
                   && MapFile::write(path, target, error);
    if (written && !MapFile::write(m_path, left, error)) {
        written = false;
        QString again;
        if (!MapFile::write(path, before, again))
            error += QLatin1Char('\n') + again;
    }
    if (!written) {
        showCondition();
        warn(this, title, error);
        return;
    }
    m_savedMap = left;
    takeSavedMap();
}

bool MainWindow::confirmCut(const QString &title, const QString &question, int cut)
{
    if (cut <= 0)
        return true;
    QMessageBox box(QMessageBox::Question, title,
                    question + QLatin1Char('\n') + tr("Links removed: %1").arg(cut),
                    QMessageBox::Yes | QMessageBox::Cancel, this);
    box.setTextFormat(Qt::PlainText); // names come from the user
    box.setDefaultButton(QMessageBox::Yes);
    setTextPixels(&box, EDIT_TEXT_PIXELS);
    return execDialog(box) == QMessageBox::Yes;
}

void MainWindow::makeAreaMap(int area)
{
    if (m_shown < 0 || !leaveMap() || !canSplitArea(m_editor->map(), area))
        return;
    const QString title = tr("Make a map");
    const QString areaTitle = m_editor->map().areas.at(area).title.simplified();
    const int number = nextBranchNumber(QFileInfo(m_path).absolutePath());
    // Tried on copies first, to tell what would be lost.
    NetworkMap left = m_editor->map();
    NetworkMap target;
    MapNode back;
    back.kind = NodeKind::Uplink;
    addNode(target, back);
    const int cut =
        splitArea(left, target, area, number, areaTitle, MapEditor::GRID_STEP).cutLinks;
    if (!confirmCut(title, title + QLatin1Char('?'), cut))
        return;
    const QString path = createMapFile(title, number, areaTitle);
    if (path.isEmpty())
        return;

    QString error;
    AreaSplit split;
    left = m_editor->map();
    // The map at the top of the set becomes a main one.
    left.isMain = left.isMain || m_set.maps().at(m_shown).parent < 0;
    bool written = MapFile::read(path, target, error);
    if (written) {
        split = splitArea(left, target, area, number, parseMapFileName(path).name,
                          MapEditor::GRID_STEP);
        // The new map first: a node may be in both for a moment, never in none.
        written = keepOutsideChange(error) && backUp(m_path, error)
                  && MapFile::write(path, target, error) && MapFile::write(m_path, left, error);
    }
    if (!written) {
        QFile::remove(path);
        showCondition();
        warn(this, title, error);
        return;
    }
    m_savedMap = left;
    takeSavedMap();
    const int branch = m_set.branchAt(m_shown, split.pill);
    if (branch >= 0)
        goToMap(branch, false);
}

bool MainWindow::saveMap()
{
    QString error;
    if (keepOutsideChange(error) && backUp(m_path, error)
        && MapFile::write(m_path, m_editor->map(), error)) {
        error.clear();
        m_savedMap = m_editor->map();
    }
    m_saveError = error;
    showCondition();
    return m_saveError.isEmpty();
}

bool MainWindow::keepOutsideChange(QString &error)
{
    if (!QFile::exists(m_path) || MapFile::holds(m_path, m_savedMap))
        return true;
    const QString kept = JsonFile::keepAside(m_path, error);
    if (kept.isEmpty())
        return false;
    m_outsideChange = withPlace(m_path, tr("changed by another program, kept as %1").arg(kept));
    return true;
}

bool MainWindow::backUp(const QString &path, QString &error)
{
    if (!m_backedUp.contains(path)) {
        if (!JsonFile::backUp(path, error))
            return false;
        m_backedUp.insert(path);
    }
    return true;
}

bool MainWindow::leaveMap()
{
    if (m_saveError.isEmpty() || saveMap())
        return true;
    if (warn(this, mapName(m_path), m_saveError, QMessageBox::Discard | QMessageBox::Cancel,
             QMessageBox::Cancel)
        != QMessageBox::Discard)
        return false;
    takeSavedMap();
    return true;
}

void MainWindow::reloadMaps()
{
    if (!leaveMap())
        return;
    // With no map shown there is nothing to keep.
    if (!m_hasMap) {
        openMap(m_path);
        return;
    }
    // Into a copy: a file half written does not end the watching.
    MapSet read = m_set;
    QString error;
    if (!read.load(m_path, error, m_set.maps().first().path)) {
        warn(this, mapName(m_path), error, QMessageBox::Ok, QMessageBox::Ok);
        return;
    }
    m_set = read;
    m_shown = m_set.indexOf(m_path);
    // As when opened: the next edit keeps the file as it is now.
    m_backedUp.clear();
    m_saveError.clear();
    m_outsideChange.clear();
    m_monitor->updateMap(watchedMap());
    showSetMap();
    reviewStates();
}

void MainWindow::takeSavedMap()
{
    m_set.load(m_path, m_savedMap);
    m_shown = m_set.indexOf(m_path);
    m_monitor->updateMap(watchedMap());
    m_saveError.clear();
    showSetMap();
    // Falls are not followed: whoever leaves the map goes on with it.
    reviewStates();
}

void MainWindow::takeEditedMap()
{
    // A branch may have come or gone with the step.
    m_set.load(m_path, m_editor->map());
    m_shown = m_set.indexOf(m_path);
    m_monitor->updateMap(watchedMap());
    reviewAlarms(); // a mark changes no state
    drawEditedMap();
    saveMap();
    enableEditActions();
}

void MainWindow::giveMarks()
{
    m_marks.clear();
    QList<SceneMark> drawn;
    for (const MapNode &node : m_editor->shownMap().nodes) {
        const QList<NodeMark> marks = m_set.marks(m_shown, node.id);
        for (const NodeMark &mark : marks) {
            QString text = mark.name;
            if (mark.map >= 0 && mark.map != m_shown)
                text += QStringLiteral(" \u00b7 ") + m_set.maps().at(mark.map).fileName.name;
            drawn.append({node.id, text, mark.label.isEmpty() ? text : mark.label});
            m_marks.append(mark);
        }
    }
    m_view->mapScene()->setMarks(drawn);
}

void MainWindow::goToMark(int mark)
{
    const int map = m_marks.value(mark).map;
    if (map >= 0)
        goToMap(map, false);
}

void MainWindow::showMarkMenu(int mark)
{
    const NodeMark chosenMark = m_marks.value(mark);
    const int owner = m_view->mapScene()->markNode(mark);
    QMenu menu(this);
    setTextPixels(&menu, EDIT_TEXT_PIXELS);
    QAction *go = nullptr;
    QAction *remove = nullptr;
    if (chosenMark.map >= 0 && chosenMark.map != m_shown)
        go = menu.addAction(tr("Go to"));
    if (chosenMark.isOwn && !m_editor->isLocked())
        remove = menu.addAction(tr("Delete mark"));
    if (menu.isEmpty())
        return;
    const QAction *chosen = menu.exec(QCursor::pos());
    if (chosen && chosen == go)
        goToMark(mark);
    else if (chosen && chosen == remove)
        m_editor->setMark(owner, QString());
}

void MainWindow::addMarkTargets(QMenu &menu, int node,
                                QHash<const QAction *, std::pair<int, int>> &targets)
{
    const int index = nodeIndex(m_editor->map(), node);
    const int id = m_set.joinedId(m_shown, node);
    const NetworkMap &joined = m_set.joined();
    const QHash<int, int> parents = nodeParents(joined);
    // A node has one way to the root.
    if (index < 0 || !canBeMarkEnd(m_editor->map().nodes.at(index))
        || !m_editor->map().nodes.at(index).markTo.isEmpty() || id == joined.root
        || parents.value(id) != NO_NODE)
        return;
    QMenu *maps = nullptr;
    for (int i = 0; i < int(m_set.maps().size()); ++i) {
        const SetMap &set = m_set.maps().at(i);
        QMenu *nodes = nullptr;
        for (const MapNode &other : set.map.nodes) {
            if (!canBeMarkEnd(other))
                continue;
            // Not one that hangs on this node: that would be a ring.
            int above = set.ids.value(other.id);
            while (above != NO_NODE && above != id)
                above = parents.value(above);
            if (above == id)
                continue;
            if (!maps) {
                maps = menu.addMenu(tr("Link by mark"));
                setTextPixels(maps, EDIT_TEXT_PIXELS);
            }
            if (!nodes) {
                nodes = maps->addMenu(QString(set.fileName.name)
                                          .replace(QLatin1Char('&'), QLatin1String("&&")));
                setTextPixels(nodes, EDIT_TEXT_PIXELS);
            }
            targets.insert(nodes->addAction(QString(other.name).replace(
                               QLatin1Char('&'), QLatin1String("&&"))),
                           {i, other.id});
        }
    }
}

void MainWindow::linkByMark(int node, int map, int target)
{
    if (map == m_shown) {
        m_editor->addMark(node, target);
        return;
    }
    if (map < 0 || map >= int(m_set.maps().size()) || !leaveMap())
        return;
    const QString title = tr("Link by mark");
    const QString path = m_set.maps().at(map).path;
    // Read anew: what was written there meanwhile is kept.
    NetworkMap other;
    QString error;
    bool done = MapFile::read(path, other, error);
    const int index = done ? nodeIndex(other, target) : -1;
    if (done && index < 0)
        return; // gone from its file meanwhile
    QString key;
    if (done && other.nodes.at(index).key.isEmpty()) {
        key = ensureKey(other.nodes[index]);
        done = backUp(path, error) && MapFile::write(path, other, error);
    } else if (done) {
        key = other.nodes.at(index).key;
    }
    if (!done) {
        warn(this, title, error);
        return;
    }
    m_editor->setMark(node, key);
}

void MainWindow::drawEditedMap()
{
    giveMarks();
    m_view->redrawMap(m_set.withShortcuts(m_editor->shownMap()));
    showDoors();
    showOrigins();
    showStates();
    showTitle();
    showStats();
}

void MainWindow::showOrigins()
{
    const NetworkMap &joined = m_set.joined();
    const QHash<int, int> parents = nodeParents(joined);
    for (const MapNode &node : m_editor->map().nodes) {
        if (!node.isShortcut())
            continue;
        const int id = m_set.joinedId(m_shown, node.id);
        const int index = nodeIndex(joined, id);
        QString origin = tr("Node not found");
        if (index >= 0) {
            origin = withPlace(tr("Shortcut of"), joined.nodes.at(index).name);
            const int parent = nodeIndex(joined, parents.value(id));
            if (parent >= 0)
                origin += QLatin1Char('\n') + withPlace(tr("Linked to"), joined.nodes.at(parent).name);
        }
        m_view->mapScene()->setNodeOrigin(node.id, origin);
    }
}

void MainWindow::showStates()
{
    MapScene *scene = m_view->mapScene();
    const QList<int> ids = scene->nodeIds();
    for (int id : ids) {
        const NodeState own = m_monitor->state(m_set.joinedId(m_shown, id));
        const QList<int> behind = m_set.behind(m_shown, id);
        QList<NodeState> states;
        for (int each : behind)
            states.append(m_monitor->state(each));
        scene->setNodeState(id, own, gatheredState(own, states), linkState(own, states));
    }
    for (int i = 0; i < int(m_marks.size()); ++i) {
        const NodeMark &mark = m_marks.at(i);
        scene->setMarkState(i, m_monitor->state(m_set.joinedId(mark.map, mark.node)));
    }
}

int MainWindow::doorTarget(int id) const
{
    const int branch = m_set.branchAt(m_shown, id);
    if (branch >= 0)
        return branch;
    const NetworkMap &map = m_editor->map();
    const int index = nodeIndex(map, id);
    if (index < 0 || map.nodes.at(index).kind != NodeKind::Uplink || m_shown < 0)
        return -1;
    return m_set.maps().at(m_shown).parent;
}

void MainWindow::showDoors()
{
    QSet<int> doors;
    for (const MapNode &node : m_editor->map().nodes) {
        if (doorTarget(node.id) >= 0)
            doors.insert(node.id);
    }
    m_view->mapScene()->setDoors(doors);
    m_editor->setDoors(doors);
}

QAction *MainWindow::addDoor(QMenu &menu, const QSet<int> &nodes)
{
    if (nodes.size() != 1)
        return nullptr;
    const int id = *nodes.constBegin();
    const int target = doorTarget(id);
    if (target < 0)
        return nullptr;
    QAction *door = menu.addAction(m_set.branchAt(m_shown, id) == target ? tr("Open branch")
                                                                         : tr("Back"));
    menu.addSeparator();
    return door;
}

QAction *MainWindow::addPing(QMenu &menu, const QSet<int> &nodes)
{
    if (nodes.size() != 1)
        return nullptr;
    const NetworkMap &map = m_editor->map();
    if (map.nodes.at(nodeIndex(map, *nodes.constBegin())).host.isEmpty())
        return nullptr;
    return menu.addAction(tr("Ping"));
}

QAction *MainWindow::addWebPage(QMenu &menu, const QSet<int> &nodes)
{
    if (nodes.size() != 1)
        return nullptr;
    const NetworkMap &map = m_editor->map();
    if (map.nodes.at(nodeIndex(map, *nodes.constBegin())).host.isEmpty())
        return nullptr;
    return menu.addAction(tr("Open in browser"));
}

void MainWindow::openWebPage(int id)
{
    const NetworkMap &map = m_editor->map();
    const MapNode &node = map.nodes.at(nodeIndex(map, id));
    const QUrl url = webUrl(node);
    if (url.isValid() && QDesktopServices::openUrl(url))
        return;
    warn(this, node.name, tr("Cannot open the browser") + QStringLiteral(": ") + node.host);
}

QAction *MainWindow::addNodeHistory(QMenu &menu, const QSet<int> &nodes)
{
    if (nodes.size() != 1
        || !historyPlaces().contains(m_set.joinedId(m_shown, *nodes.constBegin())))
        return nullptr;
    return menu.addAction(tr("History"));
}

QAction *MainWindow::addOriginal(QMenu &menu, const QSet<int> &nodes)
{
    if (nodes.size() != 1)
        return nullptr;
    const NetworkMap &map = m_editor->map();
    const MapNode &node = map.nodes.at(nodeIndex(map, *nodes.constBegin()));
    if (!node.isShortcut() || !m_set.shortcutTarget(node.shortcutOf))
        return nullptr;
    return menu.addAction(tr("To original"));
}

void MainWindow::goToOriginal(int shortcut)
{
    const NetworkMap &map = m_editor->map();
    const QString key = map.nodes.at(nodeIndex(map, shortcut)).shortcutOf;
    const auto place = m_set.placeOfKey(key);
    goToNode(m_set.joinedId(place.first, place.second));
}

void MainWindow::goToNode(int joinedId)
{
    goToMap(m_set.mapOf(joinedId), false);
    // Looked up again: the map may have stayed, or lost changes discarded.
    const int index = m_set.mapOf(joinedId);
    if (index >= 0 && index == m_shown)
        m_view->showNode(m_set.maps().at(index).ids.key(joinedId, NO_NODE));
}

QList<NodeRow> MainWindow::problemRows() const
{
    const QHash<int, HistoryPlace> places = historyPlaces();
    QList<std::pair<qint64, NodeRow>> found;
    for (const MapNode &node : m_set.joined().nodes) {
        const NodeState state = m_monitor->state(node.id);
        // Those the status line counts.
        if (node.isSilent() || !places.contains(node.id)
            || (state != NodeState::Degraded && !isDown(state)))
            continue;
        const HistoryPlace place = places.value(node.id);
        const qint64 age = m_monitor->stats(node.id).stateAgeMs;
        found.append({age,
                      {node.id,
                       {place.node, place.host, place.map, StateText::name(state),
                        StateText::duration(age)},
                       stateStyle(state).color}});
    }
    // The down first, the newest of each above.
    std::sort(found.begin(), found.end(), [this](const auto &a, const auto &b) {
        const bool downA = isDown(m_monitor->state(a.second.id));
        const bool downB = isDown(m_monitor->state(b.second.id));
        return downA != downB ? downA : a.first < b.first;
    });
    QList<NodeRow> rows;
    for (const auto &each : std::as_const(found))
        rows.append(each.second);
    return rows;
}

WebStatus MainWindow::webStatus() const
{
    WebStatus status;
    status.title = mapName(m_path);
    status.counts = m_status->text();
    if (!m_banner->text().isEmpty())
        status.warnings = m_banner->text().split(QLatin1Char('\n'));
    const QList<NodeRow> problems = problemRows();
    for (const NodeRow &row : problems)
        status.problems.append(row.cells.join(QStringLiteral("  ")));
    if (m_alarms->isPending())
        status.acknowledge = m_acknowledgeAction->text();
    return status;
}

QByteArray MainWindow::webPicture() const
{
    MapScene *scene = m_view->mapScene();
    const double margin = WEB_PICTURE_MARGIN;
    const QRectF area = scene->itemsBoundingRect().adjusted(-margin, -margin, margin, margin);
    const double scale = std::min({WEB_PICTURE_SCALE, WEB_PICTURE_SIZE.width() / area.width(),
                                   WEB_PICTURE_SIZE.height() / area.height()});
    QImage image((area.size() * scale).toSize(), QImage::Format_RGB32);
    image.fill(color::BACKGROUND);
    QPainter painter(&image);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    scene->render(&painter, QRectF(), area);
    painter.end();
    QByteArray png;
    QBuffer buffer(&png);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return png;
}

void MainWindow::showProblems()
{
    NodeListDialog dialog(tr("Problems"), tr("Go to"),
                          {tr("Node"), tr("Address"), tr("Map"), tr("State"), tr("For")},
                          problemRows(), false, this);
    setTextPixels(&dialog, EDIT_TEXT_PIXELS);
    if (execDialog(dialog) == QDialog::Accepted)
        goToNode(dialog.chosen());
}

void MainWindow::findNode()
{
    const QHash<int, HistoryPlace> places = historyPlaces();
    QList<NodeRow> rows;
    for (auto it = places.cbegin(); it != places.cend(); ++it)
        rows.append({it.key(), {it->node, it->host, it->map}, QColor()});
    std::sort(rows.begin(), rows.end(), [](const NodeRow &a, const NodeRow &b) {
        return a.cells.first().localeAwareCompare(b.cells.first()) < 0;
    });
    NodeListDialog dialog(tr("Find"), tr("Go to"), {tr("Node"), tr("Address"), tr("Map")}, rows,
                          true, this);
    setTextPixels(&dialog, EDIT_TEXT_PIXELS);
    if (execDialog(dialog) == QDialog::Accepted)
        goToNode(dialog.chosen());
}

void MainWindow::showNodeHistory(int id)
{
    showHistory(historyPlaces().value(m_set.joinedId(m_shown, id)));
}

void MainWindow::showPing(int id)
{
    const NetworkMap &map = m_editor->map();
    const MapNode &node = map.nodes.at(nodeIndex(map, id));
    const QList<PingDialog *> open = findChildren<PingDialog *>();
    for (PingDialog *dialog : open) {
        if (dialog->isVisible() && hostKey(dialog->host()) == hostKey(node.host)) {
            dialog->raise();
            dialog->activateWindow();
            return;
        }
    }
    // Not modal: the map goes on being watched. It deletes itself when closed.
    QHash<QString, QString> names;
    for (const MapNode &other : m_set.joined().nodes) {
        if (!other.host.isEmpty())
            names.insert(hostKey(other.host), other.name);
    }
    PingDialog *dialog =
        new PingDialog(node.name, node.host, m_monitor->config().forNode(node.limits).timeoutMs,
                       names, this);
    setTextPixels(dialog, EDIT_TEXT_PIXELS);
    dialog->show();
}

void MainWindow::goToMap(int index, bool automatic)
{
    if (index < 0 || index >= int(m_set.maps().size()))
        return;
    if (index == m_shown) {
        m_autoShown = m_autoShown && automatic;
        return;
    }
    const QString path = m_set.maps().at(index).path;
    if (!leaveMap())
        return;
    index = m_set.indexOf(path);
    if (index < 0)
        return; // only the changes discarded led there
    m_path = path;
    m_shown = index;
    m_autoShown = automatic;
    m_saveError.clear();
    m_outsideChange.clear();
    showSetMap();
}

void MainWindow::showSetMap()
{
    const NetworkMap map = m_shown >= 0 ? m_set.maps().at(m_shown).map : NetworkMap();
    setWindowTitle(QFileInfo(m_path).isFile() ? mapName(m_path) + QStringLiteral(" - Pingala")
                                              : QStringLiteral("Pingala"));
    m_savedMap = map;
    m_editor->open(map);
    giveMarks();
    m_view->setMap(m_set.withShortcuts(map));
    showDoors();
    showOrigins();
    showStates(); // what rests is not merely unknown
    showAlarms();
    showTitle();
    showStats();
    showCondition();
    enableEditActions();
}

void MainWindow::showTitle()
{
    const QString name = QStringLiteral("[ %1 ]").arg(mapName(m_path));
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

void MainWindow::openMap(const QString &path, const QString &top)
{
    m_path = QFileInfo(path).absoluteFilePath();
    // With a map wanted at the top it is the same set after a rename.
    if (top.isEmpty())
        m_backedUp.clear();
    m_saveError.clear();
    m_outsideChange.clear();
    QString error;
    m_hasMap = m_set.load(m_path, error, top);
    if (!QFileInfo(m_path).isFile())
        error = withPlace(path, tr("no map"));
    m_shown = m_set.indexOf(m_path);
    m_autoShown = false;

    m_alarms->reset();
    m_summary->hide();
    m_monitor->setMap(watchedMap());
    const QHash<int, NodeState> states = nodeStates();
    recordHistory(states); // what was down on the map left is watched no more
    m_status->setCounts(countStates(m_set.joined(), states));
    showSetMap();
    m_message->setText(error);
    m_pages->setCurrentWidget(m_hasMap ? static_cast<QWidget *>(m_view) : m_message);
}

void MainWindow::showCondition()
{
    QStringList lines;
    if (!m_saveError.isEmpty())
        lines.append(m_saveError);
    if (!m_outsideChange.isEmpty())
        lines.append(m_outsideChange);
    // Said all the time, not to be forgotten.
    if (m_pingPaused || m_drawOnly)
        lines.append(tr("Not pinging"));
    else if (!m_monitor->error().isEmpty())
        lines.append(m_monitor->error());
    else if (!m_monitor->isOnline())
        lines.append(tr("No network"));
    if (!m_notifier->error().isEmpty())
        lines.append(m_notifier->error());
    if (!m_syslog->error().isEmpty())
        lines.append(m_syslog->error());
    if (!m_alarms->sound().error().isEmpty())
        lines.append(m_alarms->sound().error());
    // Asked of before the server is made.
    if (m_web && !m_web->error().isEmpty())
        lines.append(m_web->error());
    if (!m_screenAwake->error().isEmpty())
        lines.append(m_screenAwake->error());
    if (!m_historyError.isEmpty())
        lines.append(m_historyError);
    if (m_settingsLost)
        lines.append(JsonFile::cannotWrite(AppSettings::settingsFile(), QString()));
    lines.append(m_set.problems());
    const NetworkMap &joined = m_set.joined();
    const QList<QList<int>> sameHost = sameHostNodes(joined);
    for (const QList<int> &group : sameHost) {
        QStringList names;
        for (int id : group)
            names.append(joined.nodes.at(nodeIndex(joined, id)).name);
        const QString host = joined.nodes.at(nodeIndex(joined, group.first())).host;
        lines.append(withPlace(host, tr("the same address at %1").arg(names.join(QStringLiteral(", ")))));
    }
    m_banner->setText(lines.join(QLatin1Char('\n')));
    m_banner->setVisible(!lines.isEmpty());
}

void MainWindow::showStats()
{
    MapScene *scene = m_view->mapScene();
    const QList<int> ids = scene->nodeIds();
    for (int id : ids)
        scene->setNodeStats(id, m_monitor->stats(m_set.joinedId(m_shown, id)));
    m_view->refreshInfo();
}

void MainWindow::changeEvent(QEvent *event)
{
    QMainWindow::changeEvent(event);
    // The system may change it too.
    if (event->type() == QEvent::WindowStateChange) {
        m_fullScreenAction->setChecked(isFullScreen());
        keepScreenOn();
    }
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

bool MainWindow::mayQuit()
{
    // The end of the session of the system is not to be held up.
    if (m_restarting || qGuiApp->isSavingSession() || !AppSettings::confirmQuit())
        return true;
    QMessageBox question(QMessageBox::Question, m_quitAction->text().remove(QLatin1Char('&')),
                         tr("Quit %1?").arg(QCoreApplication::applicationName()),
                         QMessageBox::Yes | QMessageBox::Cancel, this);
    // Space, which acknowledges alarms, must not end the program.
    question.setDefaultButton(QMessageBox::Cancel);
    setTextPixels(&question, EDIT_TEXT_PIXELS);
    return execDialog(question) == QMessageBox::Yes;
}

void MainWindow::endBySystem()
{
    m_systemEnd = true;
    close();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (m_systemEnd) {
        // One more try; what cannot be saved is not asked about.
        if (!m_saveError.isEmpty())
            saveMap();
    } else if (!mayQuit() || !leaveMap()) {
        event->ignore();
        return;
    }
    AppSettings::setWindowGeometry(saveGeometry());
    writeProgramEvent(HistoryEvent::Kind::Stopped);
    QMainWindow::closeEvent(event);
}

} // namespace pingala
