#include "mainwindow.h"

#include "appsettings.h"
#include "jsonio.h"
#include "language.h"
#include "mapscene.h"
#include "mapview.h"
#include "monitor.h"
#include "networkmap.h"
#include "theme.h"

#include <QAction>
#include <QActionGroup>
#include <QCloseEvent>
#include <QDir>
#include <QEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QPalette>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>

namespace netmon {

namespace {

const QSize DEFAULT_WINDOW_SIZE(1280, 720);
const int MESSAGE_MARGIN = 40;
const char MAP_FILE_FILTER[] = "*.json";
const int MESSAGE_TEXT_PIXELS = 20;
const int BANNER_MARGIN = 10;
const int TITLE_TEXT_PIXELS = 24;
const int TITLE_MARGIN = 6;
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

void setTextPixels(QWidget *widget, int pixels, bool bold = false)
{
    QFont font = widget->font();
    font.setPixelSize(pixels);
    font.setBold(bold);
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
    , m_title(new QLabel)
    , m_pages(new QStackedWidget(this))
    , m_view(new MapView)
    , m_message(messageLabel(MESSAGE_MARGIN))
    , m_banner(messageLabel(BANNER_MARGIN))
    , m_monitor(new Monitor(AppSettings::monitorConfig(), Pinger::create(), this))
{
    QPalette bannerPalette = m_banner->palette();
    bannerPalette.setColor(QPalette::Window, color::BANNER);
    m_banner->setPalette(bannerPalette);
    m_banner->setAutoFillBackground(true);
    m_banner->hide();

    m_title->setTextFormat(Qt::PlainText);
    m_title->setMargin(TITLE_MARGIN);
    setTextPixels(m_title, TITLE_TEXT_PIXELS, true);

    m_pages->addWidget(m_view);
    m_pages->addWidget(m_message);
    QWidget *content = new QWidget;
    QVBoxLayout *layout = new QVBoxLayout(content);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(m_title);
    layout->addWidget(m_banner);
    layout->addWidget(m_pages, 1);
    setCentralWidget(content);
    createMenus();

    connect(m_monitor, &Monitor::stateChanged, m_view->mapScene(), &MapScene::setNodeState);
    connect(m_monitor, &Monitor::conditionChanged, this, &MainWindow::showCondition);
    QTimer *statsTimer = new QTimer(this);
    connect(statsTimer, &QTimer::timeout, this, &MainWindow::showStats);
    statsTimer->start(STATS_INTERVAL_MS);

    if (!restoreGeometry(AppSettings::windowGeometry()))
        resize(DEFAULT_WINDOW_SIZE);
}

void MainWindow::createMenus()
{
    m_mapMenu = menuBar()->addMenu(QString());
    m_mapListMenu = m_mapMenu->addMenu(QString());
    connect(m_mapMenu, &QMenu::aboutToShow, this, &MainWindow::listMaps);
    m_openAction = m_mapMenu->addAction(QString(), this, &MainWindow::browseForMap);
    m_openAction->setShortcut(QKeySequence(QKeySequence::Open));
    m_mapMenu->addSeparator();
    m_fitAction = m_mapMenu->addAction(QString(), m_view, &MapView::fitMap);
    m_fitAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_0));
    m_mapMenu->addSeparator();
    m_quitAction = m_mapMenu->addAction(QString(), this, &QWidget::close);
    m_quitAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Q));

    m_settingsMenu = menuBar()->addMenu(QString());
    m_languageMenu = m_settingsMenu->addMenu(QString());
    QActionGroup *languages = new QActionGroup(this);
    // An empty code follows the system.
    const auto addLanguage = [&](const QString &code, const QString &name) {
        QAction *action = m_languageMenu->addAction(name);
        action->setCheckable(true);
        action->setChecked(code == AppSettings::language());
        languages->addAction(action);
        connect(action, &QAction::triggered, this, [code] {
            AppSettings::setLanguage(code);
            installLanguage();
        });
        return action;
    };
    m_systemLanguageAction = addLanguage(QString(), QString());
    const QStringList codes = supportedLanguages();
    for (const QString &code : codes)
        addLanguage(code, languageName(code));

    retranslate();
}

void MainWindow::retranslate()
{
    m_mapMenu->setTitle(tr("&Map"));
    m_mapListMenu->setTitle(tr("&Choose"));
    m_openAction->setText(tr("&Open"));
    m_fitAction->setText(tr("&Fit"));
    m_quitAction->setText(tr("&Quit"));
    m_settingsMenu->setTitle(tr("&Settings"));
    m_languageMenu->setTitle(tr("&Language"));
    m_systemLanguageAction->setText(tr("System"));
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
    AppSettings::setCurrentMap(path);
    openMap(path);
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
    const bool isFile = QFileInfo(path).isFile();
    m_title->setText(isFile ? mapName(path) : QString());
    m_title->setVisible(isFile);
    setWindowTitle(isFile ? mapName(path) + QStringLiteral(" - NetMon") : QStringLiteral("NetMon"));
    if (!isFile) {
        showMessage(withPlace(path, tr("no map")));
        return;
    }
    NetworkMap map;
    QString error;
    if (!MapFile::read(path, map, error)) {
        showMessage(error);
        return;
    }
    if (map.nodes.isEmpty()) {
        showMessage(withPlace(path, tr("the map is empty")));
        return;
    }
    m_view->setMap(map);
    m_monitor->setMap(map);
    showStats();
    m_pages->setCurrentWidget(m_view);
    m_fitAction->setEnabled(true);
}

void MainWindow::showCondition()
{
    const QString text = !m_monitor->error().isEmpty() ? m_monitor->error()
                         : m_monitor->isOnline()       ? QString()
                                                       : tr("No network");
    m_banner->setText(text);
    m_banner->setVisible(!text.isEmpty());
}

void MainWindow::showStats()
{
    MapScene *scene = m_view->mapScene();
    const QList<int> ids = scene->nodeIds();
    for (int id : ids)
        scene->setNodeStats(id, m_monitor->stats(id));
}

void MainWindow::showMessage(const QString &text)
{
    m_monitor->setMap(NetworkMap());
    m_message->setText(text);
    m_pages->setCurrentWidget(m_message);
    m_fitAction->setEnabled(false);
}

void MainWindow::changeEvent(QEvent *event)
{
    QMainWindow::changeEvent(event);
    if (event->type() != QEvent::LanguageChange)
        return;
    retranslate();
    showCondition();
    // A message is said again in the new language; a map stays as it is.
    if (m_pages->currentWidget() == m_message)
        openMap(m_path);
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    AppSettings::setWindowGeometry(saveGeometry());
    QMainWindow::closeEvent(event);
}

} // namespace netmon
