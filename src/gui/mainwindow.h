#pragma once

#include <QMainWindow>
#include <QString>

class QAction;
class QLabel;
class QMenu;
class QStackedWidget;

namespace netmon {

class MapView;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

    // Shows the map of this file, or in its place what is wrong with it.
    void openMap(const QString &path);

protected:
    void changeEvent(QEvent *event) override;
    void closeEvent(QCloseEvent *event) override;

private:
    void createMenus();
    // Sets every text of the window in the current language.
    void retranslate();
    void showMessage(const QString &text);

    QStackedWidget *m_pages;
    MapView *m_view;
    QLabel *m_message;
    // The file last given to openMap().
    QString m_path;
    QMenu *m_mapMenu = nullptr;
    QMenu *m_languageMenu = nullptr;
    QAction *m_fitAction = nullptr;
    QAction *m_quitAction = nullptr;
    QAction *m_systemLanguageAction = nullptr;
};

} // namespace netmon
