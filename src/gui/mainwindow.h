#pragma once

#include "mapeditor.h"
#include "networkmap.h"
#include "nodestate.h"

#include <QHash>
#include <QMainWindow>
#include <QString>

class QAction;
class QFrame;
class QLabel;
class QMenu;
class QPushButton;
class QStackedWidget;

namespace netmon {

class Alarms;
class MapView;
class Monitor;
class PictureShift;
class ScreenKeeper;
class ScriptNotifier;
class Screensaver;
class StatusLine;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    // Shows the map of this file, or in its place what is wrong with it.
    void openMap(const QString &path);
    // Shows the map chosen last, or the first one in the maps folder.
    void openCurrentMap();

protected:
    void changeEvent(QEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    void createMenus();
    void createMenuButton();
    void createEditMenu();
    // Sets every text of the window in the current language.
    void retranslate();
    // Fills the list of maps anew: files come and go.
    void listMaps();
    void browseForMap();
    // Opens the map now and at every start.
    void chooseMap(const QString &path);

    // Asks for a name and makes an empty map.
    void createMap();
    // Nothing of a locked map can be changed but the marks of nodes.
    void lockMap(bool locked);
    // Buttons over the map.
    void createOverlays();
    // Of the nodes of the map, by number.
    QHash<int, NodeState> nodeStates() const;
    // Looks whether the states of now are an alarm.
    void reviewAlarms();
    void showAlarms();
    // Out of work hours: sends what the last review has found.
    void notifyOfNodes(const QHash<int, NodeState> &states);
    void showScreensaver(bool on);
    void beginWork();
    void endWork();
    // Gives the alarms again, and says what went wrong since the
    // end of the day before.
    void sumUpNight();
    // The action says what it will do.
    void nameLockAction();
    // Writes the map of the editor into its file; a failure is shown over the
    // map until a writing succeeds. The file as it was opened is kept as a
    // backup.
    bool saveMap();
    // False when the map could not be saved and the user wants to stay with
    // it.
    bool leaveMap();
    void takeEditedMap();
    // Draws the map of the editor with the states known now.
    void drawEditedMap();
    void showTitle();
    void enableEditActions();
    // Asks first.
    void removeSelected();
    // What is selected, in words.
    QString selectionText() const;
    // Of what is selected, or of the map when nothing is; false when the user
    // has cancelled.
    bool editProperties();
    void editSettings();
    // What can be done with what is at the position.
    void showMenu(const QPointF &position);
    // That of a locked map.
    void showLockedMenu(const QPointF &position);
    // The items of a menu that mark nodes, on a locked map too.
    struct NodeMarks
    {
        const QAction *maintenance = nullptr;
        QAction *roundTheClock = nullptr;
    };
    NodeMarks addMarks(QMenu &menu, const QSet<int> &nodes);
    // Does nothing when another item was chosen, or none.
    void applyMark(const NodeMarks &marks, const QAction *chosen, const QSet<int> &nodes);
    // All of these nodes have it.
    bool haveFlag(const QSet<int> &nodes, bool MapNode::*flag) const;
    // The map of the editor as the monitor is to know it now.
    NetworkMap watchedMap() const;
    // Gives every node drawn the state known now.
    void showStates();

    // That the map is not saved, why nothing is asked, that there is no
    // network, or why a message was not sent.
    void showCondition();
    // Brings the numbers on the map up to date.
    void showStats();

    // All the rest, or the screensaver.
    QStackedWidget *m_screens;
    Screensaver *m_screensaver;
    QStackedWidget *m_pages;
    MapView *m_view;
    QLabel *m_message;
    QLabel *m_banner;
    Monitor *m_monitor;
    Alarms *m_alarms;
    ScreenKeeper *m_screenKeeper;
    ScriptNotifier *m_notifier;
    PictureShift *m_pictureShift;
    // The file last given to openMap().
    QString m_path;
    // That file could be read: its map is in the editor.
    bool m_hasMap = false;
    bool m_backedUp = false;
    // Why the map is not saved; empty when it is.
    QString m_saveError;
    MapEditor *m_editor;

    QMenu *m_editMenu = nullptr;
    QAction *m_lockAction = nullptr;
    QAction *m_undoAction = nullptr;
    QAction *m_redoAction = nullptr;
    QAction *m_duplicateAction = nullptr;
    QAction *m_deleteAction = nullptr;
    QAction *m_largerAction = nullptr;
    QAction *m_smallerAction = nullptr;
    // In the corner of the map.
    StatusLine *m_status;
    // Beside it; starts the screensaver.
    QPushButton *m_screensaverButton;
    // There too while the map is not locked.
    QPushButton *m_lockButton;
    // While there is an alarm to acknowledge.
    QPushButton *m_acknowledgeButton;
    // What went wrong at night, until it is closed.
    QFrame *m_summary;
    QLabel *m_summaryText;
    QPushButton *m_summaryButton;
    // Opens the main menu; left of the name of the map, over all pages.
    QPushButton *m_menuButton;
    QMenu *m_mainMenu = nullptr;
    QMenu *m_mapListMenu = nullptr;
    QAction *m_newAction = nullptr;
    QAction *m_openAction = nullptr;
    QAction *m_propertiesAction = nullptr;
    QAction *m_fitAction = nullptr;
    QAction *m_fullScreenAction = nullptr;
    QAction *m_quitAction = nullptr;
    QAction *m_settingsAction = nullptr;
    QAction *m_acknowledgeAction = nullptr;
};

} // namespace netmon
