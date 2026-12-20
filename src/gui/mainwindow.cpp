#include "mainwindow.h"

#include "appsettings.h"
#include "jsonio.h"
#include "language.h"
#include "mapview.h"
#include "networkmap.h"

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
#include <QStackedWidget>

namespace netmon {

namespace {

const QSize DEFAULT_WINDOW_SIZE(1280, 720);
const int MESSAGE_MARGIN = 40;
const char MAP_FILE_FILTER[] = "*.json";
const int MESSAGE_TEXT_PIXELS = 20;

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

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_pages(new QStackedWidget(this))
    , m_view(new MapView)
    , m_message(new QLabel)
{
    m_message->setAlignment(Qt::AlignCenter);
    m_message->setMargin(MESSAGE_MARGIN);
    m_message->setWordWrap(true);
    // The text holds paths and words out of the user's files.
    m_message->setTextFormat(Qt::PlainText);
    m_message->setTextInteractionFlags(Qt::TextSelectableByMouse);
    QFont font = m_message->font();
    font.setPixelSize(MESSAGE_TEXT_PIXELS);
    m_message->setFont(font);

    m_pages->addWidget(m_view);
    m_pages->addWidget(m_message);
    setCentralWidget(m_pages);
    createMenus();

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

    m_languageMenu = menuBar()->addMenu(QString());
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
    m_pages->setCurrentWidget(m_view);
    m_fitAction->setEnabled(true);
}

void MainWindow::showMessage(const QString &text)
{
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
