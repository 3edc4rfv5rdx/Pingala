#pragma once

#include "alarmtracker.h"
#include "history.h"
#include "mapeditor.h"
#include "mapset.h"
#include "networkmap.h"
#include "nodestate.h"
#include "pinger.h"
#include "syslog.h"

#include <QHash>
#include <QMainWindow>
#include <QString>

#include <memory>
#include <optional>

class QAction;
class QFrame;
class QLabel;
class QMenu;
class QPushButton;
class QStackedWidget;

namespace pingala {

class Alarms;
class MapView;
class Monitor;
class PictureShift;
class ScreenAwake;
class ScreenKeeper;
class ScriptNotifier;
class SyslogSender;
class Screensaver;
class SoundButton;
class StatusLine;
class Updater;
class WebServer;
struct NodeRow;
struct WebStatus;

// Of the command line: started by the copy it takes the place of.
inline constexpr char RESTARTED_OPTION[] = "restarted";

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    // With 'drawOnly', for drawing maps, this run asks no node and writes no history, whatever the
    // settings, and leaves them as they are. 'pinger' takes the place of that
    // of the system.
    explicit MainWindow(bool drawOnly = false, QWidget *parent = nullptr,
                        std::unique_ptr<Pinger> pinger = nullptr);
    ~MainWindow() override;

    // Shows the map of this file, or in its place what is wrong with it, and
    // watches it with its set. 'top' is the map wanted at the top of the set.
    void openMap(const QString &path, const QString &top = QString());
    // Shows the map chosen last, or the first one in the maps folder.
    void openCurrentMap();
    // Closes the window as the system asks: nothing is asked, and nothing is
    // waited for.
    void endBySystem();

protected:
    void changeEvent(QEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    void createMenus();
    void createMenuButton();
    // Beside the button of the menu.
    QPoint historyButtonPlace() const;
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
    // Asks for a name, at first 'name', and makes a map of 'number' in its
    // file name: an empty one, or a branch with its way back. What is wrong is
    // told, and the name asked for again. Returns the path; empty when the
    // user has given up.
    QString createMapFile(const QString &title, int number, QString name = QString());
    // Why a map cannot be named so, in the file of 'path'; empty when it
    // can. 'own' is the file of the map renamed, empty for a new one.
    QString nameError(const QString &name, const QString &path, const QString &own);
    // Asks for a name of the map shown, and gives it to its file and to the
    // nodes of the set leading to it that bore the old one. A branch takes
    // the first number not taken, and the nodes leading to it with it.
    void renameMap();
    // Makes a branch of the map shown and opens it. The node leads to it; for
    // NO_NODE, a new one where the menu was opened.
    void createBranch(int node);
    // Takes what is selected to another map of the set, and writes both files;
    // that is no step to be undone, and the steps before it are forgotten.
    void moveToMap(const QString &path);
    // Makes what stands in the area a map of its own, led to by a pill.
    void makeAreaMap(int area);
    // Asks whether to go on, when links are to be removed by it.
    bool confirmCut(const QString &title, const QString &question, int cut);
    // The maps of the set the nodes can be taken to: not the one shown, nor
    // those behind a branch that goes with them.
    QStringList moveTargets(const QSet<int> &nodes) const;
    // Shows another map of the set; 'automatic': not because the user asked.
    void goToMap(int index, bool automatic);
    // Puts the map of the set in m_shown into the editor and the view.
    void showSetMap();
    // The map of the set a click on the node of the map shown leads to; -1
    // when none.
    int doorTarget(int id) const;
    void showDoors();
    // Gives the scene the marks of the map shown, before it is drawn.
    void giveMarks();
    // The menu of a mark: to its other end, and, at the node that holds the
    // link and on a map not locked, to remove it.
    void showMarkMenu(int mark);
    void goToMark(int mark);
    // The submenu that links the node by a mark, when it hangs on nothing;
    // what each of its items stands for goes into 'targets'.
    void addMarkTargets(QMenu &menu, int node,
                        QHash<const QAction *, std::pair<int, int>> &targets);
    // Links the node of the map shown to the node 'target' of the map 'map'.
    void linkByMark(int node, int map, int target);
    // The nodes of the map shown that are among these nodes of the joined
    // map, or have one of them behind them.
    QSet<int> shownOf(const QSet<int> &joinedIds) const;
    // Shows the map where something has just gone down; brings back the top
    // one when all is well again in the map shown for that.
    void followFalls();
    // Whether something in the map of the set, or behind it, is down.
    bool isDownIn(int index) const;
    // Nothing of a locked map can be changed but the marks of nodes.
    void lockMap(bool locked);
    // All of them while the map is edited, or when the settings say so.
    void showAddresses();
    // Buttons over the map.
    void createOverlays();
    // Of the nodes of the joined map, by number.
    QHash<int, NodeState> nodeStates() const;
    // Looks whether the states of now are an alarm, and writes what has
    // changed into the history.
    void reviewAlarms();
    // The same, and the map shown stays.
    void reviewStates();
    // Where each node of the joined map is drawn.
    QHash<int, HistoryPlace> historyPlaces() const;
    // Writes down what has changed since the last time.
    void recordHistory(const QHash<int, NodeState> &states);
    // A failure is shown over the map until a writing succeeds.
    // An empty server takes nothing.
    void applySyslog(bool send, const QString &server);
    void writeHistory(const HistoryEvent &event);
    void writeProgramEvent(HistoryEvent::Kind kind);
    void showAlarms();
    // Out of work hours: sends what the last review has found.
    void notifyOfNodes(const QHash<int, NodeState> &states);
    void showScreensaver(bool on);
    // In full screen and in the hours of work, as the settings ask.
    void keepScreenOn();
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
    // What another program has written into the file of the map shown is kept
    // aside, and told; false when it could not be.
    bool keepOutsideChange(QString &error);
    // Makes the backup of the file of a map of the set before its first
    // change; done already, it stays as it is.
    bool backUp(const QString &path, QString &error);
    // False when the map could not be saved and the user wants to stay with
    // it. When they do not, it is again as it was saved last: nodes may have
    // come or gone, and the numbers of the maps of the set changed.
    bool leaveMap();
    // Reads the files of the set anew, as another program has left them; what
    // is known of the nodes and the alarms stay.
    void reloadMaps();
    void takeSavedMap();
    void takeEditedMap();
    // Draws the map of the editor with the states known now.
    void drawEditedMap();
    void showTitle();
    void enableEditActions();
    // Asks first.
    void removeSelected();
    // What is selected, in words.
    QString selectionText() const;
    // Tells each shortcut of the map shown where its node is.
    void showOrigins();
    // Of the one part selected; false when the user has cancelled.
    bool editProperties();
    void editSettings();
    // Of all nodes, or opened with one of them.
    void showHistory(const std::optional<HistoryPlace> &node = std::nullopt);
    static QString aboutTitle();
    void showAbout();
    // Opens the help in the browser.
    void showHelp();
    // Closes, and starts the new build at 'program' in place of this one.
    void restartWith(const QString &program);
    // Asks the user, when the settings say so; true to quit.
    bool mayQuit();
    void showAvailableUpdate();
    // Keeps them, and gives alarms by them.
    void applyAlarmConfig(const AlarmConfig &config);
    // The outputs to choose from.
    void showSoundMenu();
    // The button says whether alarms are heard.
    void showSound();
    // What can be done with what is at the position.
    void showMenu(const QPointF &position);
    // That of a locked map.
    void showLockedMenu(const QPointF &position);
    // The items of a menu that mark nodes, on a locked map too.
    struct NodeMarks
    {
        const QAction *maintenance = nullptr;
        QAction *noAlarm = nullptr;
        QAction *roundTheClock = nullptr;
        // Those of the nodes that can be marked; with none there are no items.
        QSet<int> nodes;
    };
    NodeMarks addMarks(QMenu &menu, const QSet<int> &nodes);
    // The item that goes to the map the one node leads to; null when it
    // leads nowhere.
    QAction *addDoor(QMenu &menu, const QSet<int> &nodes);
    // The item that pings the one node by itself; null when it has no address.
    QAction *addPing(QMenu &menu, const QSet<int> &nodes);
    // The item that opens the web page of the one node; null when it has no
    // address.
    QAction *addWebPage(QMenu &menu, const QSet<int> &nodes);
    // Opens it in the browser; a failure is shown.
    void openWebPage(int id);
    // The item of the history of the one node; null when there is none.
    QAction *addNodeHistory(QMenu &menu, const QSet<int> &nodes);
    // The item that goes from the one shortcut to its node; null when it is
    // no shortcut or the node is not found.
    QAction *addOriginal(QMenu &menu, const QSet<int> &nodes);
    // Shows the map of the node of the shortcut, with the node in the middle.
    void goToOriginal(int shortcut);
    // The same for a node of the joined map; nothing for one that is not.
    void goToNode(int joinedId);
    // Asks which of all the nodes to go to, by its name or address.
    void findNode();
    // Lists the nodes that are down or poor, to go to one.
    void showProblems();
    // Those nodes, the down first, the newest of each above.
    QList<NodeRow> problemRows() const;
    // What the web page says, and its picture of the map shown, as PNG.
    WebStatus webStatus() const;
    QByteArray webPicture() const;
    void showNodeHistory(int id);
    // Opens the window that pings the node of the map shown, or brings up the
    // one open already.
    void showPing(int id);
    // Does nothing when another item was chosen, or none.
    void applyMark(const NodeMarks &marks, const QAction *chosen);
    // All of these nodes have it.
    bool haveFlag(const QSet<int> &nodes, bool MapNode::*flag) const;
    // The joined map of the set as the monitor is to know it now.
    NetworkMap watchedMap() const;
    // Gives every node drawn the state known now.
    void showStates();

    // That the map is not saved, why nothing is asked, that there is no
    // network, why a message was not sent, why alarms are not heard as
    // chosen, or why the history is not written.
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
    std::unique_ptr<ScreenAwake> m_screenAwake;
    ScriptNotifier *m_notifier;
    SyslogSender *m_syslog;
    PictureShift *m_pictureShift;
    Updater *m_updater;
    WebServer *m_web = nullptr;
    // In the corner of the map while a newer build is there.
    QLabel *m_updateLabel;
    // The file of the map shown, absolute.
    QString m_path;
    // That file could be read: its map is in the editor.
    bool m_hasMap = false;
    // The maps watched, and which of them is shown; -1 for none.
    MapSet m_set;
    int m_shown = -1;
    // The marks of the map shown, in the order the scene has them.
    QList<NodeMark> m_marks;
    // It was shown by followFalls().
    bool m_autoShown = false;
    // The setting, kept here since watchedMap() is asked for often.
    bool m_pingPaused = false;
    // The addresses are on the locked map too.
    bool m_showAddresses = false;
    // Started to draw maps: it does not ping, whatever the setting.
    const bool m_drawOnly;
    // The window closes to be opened by a new build: that was agreed to.
    bool m_restarting = false;
    // Set by endBySystem().
    bool m_systemEnd = false;
    // The files of the set that have their backups since it was opened.
    QSet<QString> m_backedUp;
    // The map shown as its file has it.
    NetworkMap m_savedMap;
    // That its file was changed by another program; empty when it was not.
    QString m_outsideChange;
    // The settings cannot be written.
    bool m_settingsLost = false;
    // Why the map is not saved; empty when it is.
    QString m_saveError;
    HistoryRecorder m_history;
    SyslogFilter m_syslogFilter;
    // Why the last event could not be written; empty when it was.
    QString m_historyError;
    MapEditor *m_editor;

    QMenu *m_editMenu = nullptr;
    QAction *m_lockAction = nullptr;
    QAction *m_mainAction = nullptr;
    QAction *m_undoAction = nullptr;
    QAction *m_redoAction = nullptr;
    QAction *m_duplicateAction = nullptr;
    QAction *m_deleteAction = nullptr;
    QAction *m_largerAction = nullptr;
    QAction *m_smallerAction = nullptr;
    // In the corner of the map.
    StatusLine *m_status;
    // Beside it: whether alarms are heard; a click turns them on or off, the
    // right button chooses the output.
    SoundButton *m_soundButton;
    // Beside it too; starts the screensaver.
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
    QPushButton *m_historyButton;
    QMenu *m_mainMenu = nullptr;
    QMenu *m_mapListMenu = nullptr;
    QAction *m_newAction = nullptr;
    QAction *m_renameAction = nullptr;
    QAction *m_reloadAction = nullptr;
    QAction *m_openAction = nullptr;
    QAction *m_fitAction = nullptr;
    QAction *m_fullScreenAction = nullptr;
    QAction *m_quitAction = nullptr;
    QAction *m_settingsAction = nullptr;
    QAction *m_findAction = nullptr;
    QAction *m_historyAction = nullptr;
    QAction *m_helpAction = nullptr;
    QAction *m_aboutAction = nullptr;
    QAction *m_acknowledgeAction = nullptr;
};

} // namespace pingala
