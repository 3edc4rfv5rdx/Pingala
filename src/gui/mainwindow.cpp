#include "mainwindow.h"

#include "appsettings.h"
#include "jsonio.h"
#include "mapview.h"
#include "networkmap.h"

#include <QAction>
#include <QCloseEvent>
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
const int MESSAGE_TEXT_PIXELS = 20;

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_pages(new QStackedWidget(this))
    , m_view(new MapView)
    , m_message(new QLabel)
{
    setWindowTitle(QStringLiteral("NetMon"));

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
    QMenu *menu = menuBar()->addMenu(tr("&Map"));
    m_fitAction = menu->addAction(tr("&Fit to window"), m_view, &MapView::fitMap);
    m_fitAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_0));
    menu->addSeparator();
    QAction *quit = menu->addAction(tr("&Quit"), this, &QWidget::close);
    quit->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Q));
}

void MainWindow::openMap(const QString &path)
{
    if (!QFileInfo::exists(path)) {
        showMessage(withPlace(tr("There is no map yet, the program looks for it here"), path));
        return;
    }
    NetworkMap map;
    QString error;
    if (!MapFile::read(path, map, error)) {
        showMessage(error);
        return;
    }
    if (map.nodes.isEmpty()) {
        showMessage(withPlace(tr("There are no nodes on the map"), path));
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

void MainWindow::closeEvent(QCloseEvent *event)
{
    AppSettings::setWindowGeometry(saveGeometry());
    QMainWindow::closeEvent(event);
}

} // namespace netmon
