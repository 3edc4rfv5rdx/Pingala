#pragma once

#include <QMainWindow>
#include <QString>

class QAction;
class QLabel;
class QMenu;
class QStackedWidget;

namespace netmon {

class MapView;
class Monitor;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

    // Shows the map of this file, or in its place what is wrong with it.
    void openMap(const QString &path);
    // Shows the map chosen last, or the first one in the maps folder.
    void openCurrentMap();

protected:
    void changeEvent(QEvent *event) override;
    void closeEvent(QCloseEvent *event) override;

private:
    void createMenus();
    // Sets every text of the window in the current language.
    void retranslate();
    // Fills the list of maps anew: files come and go.
    void listMaps();
    void browseForMap();
    // Opens the map now and at every start.
    void chooseMap(const QString &path);
    void showMessage(const QString &text);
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
    // The file last given to openMap().
    QString m_path;
    QMenu *m_mapMenu = nullptr;
    QMenu *m_mapListMenu = nullptr;
    QMenu *m_settingsMenu = nullptr;
    QMenu *m_languageMenu = nullptr;
    QAction *m_openAction = nullptr;
    QAction *m_fitAction = nullptr;
    QAction *m_quitAction = nullptr;
    QAction *m_systemLanguageAction = nullptr;
};

} // namespace netmon
