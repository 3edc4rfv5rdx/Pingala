#pragma once

#include <QMainWindow>

class QAction;
class QLabel;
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
    void closeEvent(QCloseEvent *event) override;

private:
    void createMenus();
    void showMessage(const QString &text);

    QStackedWidget *m_pages;
    MapView *m_view;
    QLabel *m_message;
    QAction *m_fitAction = nullptr;
};

} // namespace netmon
