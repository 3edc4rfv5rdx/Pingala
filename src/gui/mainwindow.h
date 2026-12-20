#pragma once

#include "mapeditor.h"
#include "networkmap.h"

#include <QHash>
#include <QMainWindow>
#include <QString>

class QAction;
class QActionGroup;
class QLabel;
class QMenu;
class QStackedWidget;
class QToolBar;

namespace netmon {

class MapView;
class Monitor;
class PictureShift;
class PropertiesPanel;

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

private:
    void createMenus();
    void createEditTools();
    // Sets every text of the window in the current language.
    void retranslate();
    // Fills the list of maps anew: files come and go.
    void listMaps();
    void browseForMap();
    // Opens the map now and at every start.
    void chooseMap(const QString &path);
    void showMessage(const QString &text);

    // Asks for a name, makes an empty map and starts editing it.
    void createMap();
    void startEditing();
    // Asks what to do with changes not saved; false when the user would
    // rather go on editing.
    bool finishEditing();
    // False when the file cannot be written; the user has been told.
    bool saveMap();
    void takeEditedMap();
    // Draws the map of the editor with the states known now.
    void drawEditedMap();
    void enableEditActions();

    // Moves the map and its name aside from their places.
    void shiftPicture(const QPoint &shift);
    // Why nothing is asked, or that there is no network.
    void showCondition();
    // Brings the numbers on the map up to date.
    void showStats();

    // The name of the map, over it.
    QLabel *m_title;
    QStackedWidget *m_pages;
    MapView *m_view;
    QLabel *m_message;
    QLabel *m_banner;
    Monitor *m_monitor;
    PictureShift *m_pictureShift;
    // The file last given to openMap().
    QString m_path;
    // What that file holds; empty when it cannot be read.
    NetworkMap m_map;
    MapEditor *m_editor;
    PropertiesPanel *m_properties;
    bool m_editing = false;

    QToolBar *m_editBar = nullptr;
    QHash<MapEditor::Tool, QAction *> m_toolActions;
    QAction *m_undoAction = nullptr;
    QAction *m_redoAction = nullptr;
    QAction *m_copyAction = nullptr;
    QAction *m_deleteAction = nullptr;
    QAction *m_largerAction = nullptr;
    QAction *m_smallerAction = nullptr;
    QAction *m_saveAction = nullptr;
    QAction *m_doneAction = nullptr;
    QMenu *m_mapMenu = nullptr;
    QMenu *m_mapListMenu = nullptr;
    QMenu *m_settingsMenu = nullptr;
    QMenu *m_languageMenu = nullptr;
    QAction *m_newAction = nullptr;
    QAction *m_openAction = nullptr;
    QAction *m_editAction = nullptr;
    QAction *m_fitAction = nullptr;
    QAction *m_quitAction = nullptr;
    QAction *m_systemLanguageAction = nullptr;
};

} // namespace netmon
