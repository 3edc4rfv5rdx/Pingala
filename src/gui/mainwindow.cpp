#include "mainwindow.h"

#include "appsettings.h"
#include "jsonio.h"
#include "language.h"
#include "mapscene.h"
#include "mapview.h"
#include "monitor.h"
#include "networkmap.h"
#include "pictureshift.h"
#include "propertiesdialog.h"
#include "theme.h"

#include <QAction>
#include <QActionGroup>
#include <QCloseEvent>
#include <QCursor>
#include <QDir>
#include <QEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QInputDialog>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPalette>
#include <QRegularExpression>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>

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
    , m_pages(new QStackedWidget(this))
    , m_view(new MapView)
    , m_message(messageLabel(MESSAGE_MARGIN))
    , m_banner(messageLabel(BANNER_MARGIN))
    , m_monitor(new Monitor(AppSettings::monitorConfig(), Pinger::create(), this))
    , m_pictureShift(new PictureShift(this))
    , m_editor(new MapEditor(this))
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
    setCentralWidget(content);
    createMenus();

    connect(m_monitor, &Monitor::stateChanged, m_view->mapScene(), &MapScene::setNodeState);
    connect(m_monitor, &Monitor::conditionChanged, this, &MainWindow::showCondition);
    connect(m_pictureShift, &PictureShift::shifted, m_view, &MapView::setShift);
    m_pictureShift->start();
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
    m_editMenu = menuBar()->addMenu(QString());
    const auto add = [&](const QKeySequence &keys, auto step) {
        QAction *action = m_editMenu->addAction(QString());
        action->setShortcut(keys);
        connect(action, &QAction::triggered, this, step);
        return action;
    };
    m_editAction = add(QKeySequence(Qt::CTRL | Qt::Key_E), [this] {
        if (m_editing)
            finishEditing();
        else
            startEditing();
        enableEditActions(); // the mark follows what came of it
    });
    m_editAction->setCheckable(true);
    m_editMenu->addSeparator();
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
    connect(steps, &QUndoStack::cleanChanged, this, &MainWindow::enableEditActions);
    enableEditActions();
}

void MainWindow::enableEditActions()
{
    m_editAction->setChecked(m_editing);
    const bool selected = m_editing && !m_editor->selection().isEmpty();
    m_undoAction->setEnabled(m_editing && m_editor->undoStack().canUndo());
    m_redoAction->setEnabled(m_editing && m_editor->undoStack().canRedo());
    m_duplicateAction->setEnabled(selected);
    m_deleteAction->setEnabled(selected);
    const int percent = m_editor->map().itemPercent;
    m_largerAction->setEnabled(m_editing && percent < MAX_ITEM_PERCENT);
    m_smallerAction->setEnabled(m_editing && percent > MIN_ITEM_PERCENT);
    m_saveAction->setEnabled(m_editing && !m_editor->undoStack().isClean());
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

bool MainWindow::removeSelected()
{
    if (m_editor->selection().isEmpty())
        return false;
    QMessageBox question(QMessageBox::Question, tr("Delete"),
                         tr("Delete %1?").arg(selectionText()),
                         QMessageBox::Yes | QMessageBox::Cancel, this);
    question.setTextFormat(Qt::PlainText); // names come from the user
    question.setDefaultButton(QMessageBox::Yes);
    setTextPixels(&question, EDIT_TEXT_PIXELS);
    if (question.exec() != QMessageBox::Yes)
        return false;
    startEditing();
    m_editor->removeSelected();
    return true;
}

void MainWindow::editProperties()
{
    if (m_editor->selection().count() > 1)
        return;
    const bool wasEditing = m_editing;
    startEditing();
    PropertiesDialog dialog(m_editor, m_monitor->config(), this);
    setTextPixels(&dialog, EDIT_TEXT_PIXELS);
    dialog.exec();
    if (!wasEditing && m_editor->undoStack().isClean())
        finishEditing();
}

void MainWindow::showMenu(const QPointF &position)
{
    m_editor->selectForMenu(position, 1 / m_view->currentScale());
    const MapSelection &selection = m_editor->selection();
    const bool single = selection.count() == 1;

    // The actions of the main menu are off while the map is not edited, so
    // this one has its own.
    QMenu menu(this);
    setTextPixels(&menu, EDIT_TEXT_PIXELS);
    QAction *edit = nullptr;
    QAction *link = nullptr;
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
        if (m_editing) {
            menu.addActions({m_undoAction, m_redoAction, m_saveAction});
            menu.addSeparator();
        }
        menu.addActions({m_editAction, m_propertiesAction, m_fitAction});
    }

    const QAction *chosen = menu.exec(QCursor::pos());
    const QList<const QAction *> steps = {edit, link, duplicate, remove, addNode, addArea};
    if (!chosen || !steps.contains(chosen)) {
        if (!m_editing)
            m_editor->cancel(); // nothing stays selected
        return;
    }

    // The change is a step of the editing, to be undone or saved like others.
    if (chosen == edit) {
        editProperties();
        return;
    }
    if (chosen == remove) {
        if (!removeSelected() && !m_editing)
            m_editor->cancel();
        return;
    }
    startEditing();
    if (chosen == link) {
        m_editor->startLink();
    } else if (chosen == duplicate) {
        m_editor->copySelected();
    } else if (chosen == addNode) {
        m_editor->addNodeAtMenu();
    } else {
        m_editor->addAreaAtMenu();
    }
}

void MainWindow::createMenus()
{
    m_mapMenu = menuBar()->addMenu(QString());
    m_mapListMenu = m_mapMenu->addMenu(QString());
    connect(m_mapMenu, &QMenu::aboutToShow, this, &MainWindow::listMaps);
    m_openAction = m_mapMenu->addAction(QString(), this, &MainWindow::browseForMap);
    m_openAction->setShortcut(QKeySequence(QKeySequence::Open));
    m_newAction = m_mapMenu->addAction(QString(), this, &MainWindow::createMap);
    m_newAction->setShortcut(QKeySequence(QKeySequence::New));
    m_saveAction = m_mapMenu->addAction(QString(), this, [this] { saveMap(); });
    m_saveAction->setShortcut(QKeySequence(QKeySequence::Save));
    m_mapMenu->addSeparator();
    m_propertiesAction = m_mapMenu->addAction(QString(), this, [this] {
        m_editor->clearSelection(); // of the map, not of a part of it
        editProperties();
    });
    m_fitAction = m_mapMenu->addAction(QString(), m_view, &MapView::fitMap);
    m_fitAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_0));
    m_mapMenu->addSeparator();
    m_quitAction = m_mapMenu->addAction(QString(), this, &QWidget::close);
    m_quitAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Q));

    createEditMenu();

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
    m_newAction->setText(tr("&New"));
    m_editMenu->setTitle(tr("&Edit"));
    m_editAction->setText(tr("Edit map"));
    m_propertiesAction->setText(tr("Map &properties"));
    m_fitAction->setText(tr("&Fit"));
    m_quitAction->setText(tr("&Quit"));
    m_settingsMenu->setTitle(tr("&Settings"));
    m_languageMenu->setTitle(tr("&Language"));
    m_systemLanguageAction->setText(tr("System"));

    m_undoAction->setText(tr("Undo"));
    m_redoAction->setText(tr("Redo"));
    m_duplicateAction->setText(tr("Duplicate"));
    m_deleteAction->setText(tr("Delete"));
    m_largerAction->setText(tr("Larger"));
    m_smallerAction->setText(tr("Smaller"));
    m_saveAction->setText(tr("Save"));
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
    if (!finishEditing())
        return;
    AppSettings::setCurrentMap(path);
    openMap(path);
}

void MainWindow::createMap()
{
    if (!finishEditing())
        return;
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
        startEditing();
        return;
    }
    QMessageBox::warning(this, tr("New map"), error);
}

void MainWindow::startEditing()
{
    if (m_editing)
        return;
    m_editing = true;
    m_pictureShift->stop(); // the map stands still under the mouse
    m_view->setEditor(m_editor);
    drawEditedMap();
    if (m_pages->currentWidget() != m_view) { // the map is empty
        m_pages->setCurrentWidget(m_view);
        m_view->fitMap();
    }
    m_fitAction->setEnabled(true);
    enableEditActions();
    m_view->setFocus();
}

bool MainWindow::finishEditing()
{
    if (!m_editing)
        return true;
    if (!m_editor->undoStack().isClean()) {
        const QMessageBox::StandardButton answer = QMessageBox::question(
            this, mapName(m_path), tr("Save the changes?"),
            QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
        if (answer == QMessageBox::Save ? !saveMap() : answer != QMessageBox::Discard)
            return false;
    }
    m_editor->open(m_map); // as it is in the file
    m_editing = false;
    m_pictureShift->start();
    m_view->setEditor(nullptr);
    enableEditActions();
    if (m_map.nodes.isEmpty())
        openMap(m_path); // says so
    else if (m_view->isFitted())
        m_view->fitMap(); // its size may have changed
    return true;
}

bool MainWindow::saveMap()
{
    if (m_editor->undoStack().isClean())
        return true;
    QString error;
    if (!MapFile::write(m_path, m_editor->map(), error)) {
        QMessageBox::warning(this, mapName(m_path), error);
        return false;
    }
    m_map = m_editor->map();
    m_editor->markSaved();
    return true;
}

void MainWindow::takeEditedMap()
{
    if (!m_editing)
        return; // only loaded, see openMap()
    m_monitor->updateMap(m_editor->map());
    drawEditedMap();
}

void MainWindow::drawEditedMap()
{
    MapScene *scene = m_view->mapScene();
    scene->setMap(m_editor->shownMap());
    const QList<int> ids = scene->nodeIds();
    for (int id : ids)
        scene->setNodeState(id, m_monitor->state(id));
    showStats();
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
    m_map = NetworkMap();
    const bool isFile = QFileInfo(path).isFile();
    m_view->setTitle(mapName(path));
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
    m_map = map;
    // Loaded before any editing: the menu asks it what was clicked on.
    m_editor->open(map);
    if (map.nodes.isEmpty()) {
        showMessage(withPlace(path, tr("the map is empty")));
        m_editAction->setEnabled(true);
        m_propertiesAction->setEnabled(true);
        return;
    }
    m_view->setMap(map);
    m_monitor->setMap(map);
    showStats();
    m_pages->setCurrentWidget(m_view);
    m_fitAction->setEnabled(true);
    m_editAction->setEnabled(true);
    m_propertiesAction->setEnabled(true);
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
    m_editAction->setEnabled(false);
    m_propertiesAction->setEnabled(false);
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
    if (!finishEditing()) {
        event->ignore();
        return;
    }
    AppSettings::setWindowGeometry(saveGeometry());
    QMainWindow::closeEvent(event);
}

} // namespace netmon
