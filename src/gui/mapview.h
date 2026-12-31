#pragma once

#include "networkmap.h"

#include <QColor>
#include <QGraphicsView>

class QFrame;
class QLabel;
class QGridLayout;
class QPushButton;
class QTimer;

namespace pingala {

class MapEditor;
class MapScene;

// Shows the map. It is kept fitted to the window until the user zooms it or
// drags it with the right or the middle button; fitMap() fits it again. On a
// locked map a click on a node shows what is known of it in a small window
// beside it, until it is closed, Esc is pressed, the node clicked again or the
// map clicked elsewhere;
// on a door of the scene the click goes to another map instead.
class MapView : public QGraphicsView
{
    Q_OBJECT

public:
    // One wheel notch changes the scale by this factor.
    static constexpr double ZOOM_STEP = 1.25;
    // Scale limits, in screen pixels per map unit.
    static constexpr double MIN_SCALE = 0.1;
    static constexpr double MAX_SCALE = 8.0;
    // A small map is not blown up beyond this to fill the window.
    static constexpr double MAX_FIT_SCALE = 2.0;

    explicit MapView(QWidget *parent = nullptr);

    MapScene *mapScene() const { return m_scene; }
    double currentScale() const { return transform().m11(); }
    // The map follows the size of the window.
    bool isFitted() const { return m_fitted; }

    void setMap(const NetworkMap &map);
    // The same map after a change: the view stays where it is.
    void redrawMap(const NetworkMap &map);
    // Puts the node in the middle at the same zoom, framed for a moment.
    void showNode(int id);
    // Written over the map, in the left top corner.
    void setTitle(const QString &title);
    // The middle of the left edge of the title.
    void setTitlePlace(const QPoint &place);
    // The left top corner of the way back of a branch: it stays there at any
    // zoom, as large as the zoom makes it, and its links follow.
    void setUplinkPlace(const QPoint &place);
    // Puts the widget over the map, at this edge or corner or in the middle; it moves
    // with the shift. The view takes it.
    void addOverlay(QWidget *widget, Qt::Alignment place);

    // Laid over the background of the map; may be transparent.
    void setFlash(const QColor &color);
    // Along the edges; an invalid colour for none.
    void setFrameColor(const QColor &color);

    // The left button is the editor's while the map is not locked.
    void setEditor(MapEditor *editor);

    // The node whose window is open; NO_NODE when none is.
    int infoNode() const { return m_infoNode; }

public slots:
    void fitMap();
    // Says anew what is known of the node of the window: it changes.
    void refreshInfo();
    void hideInfo();
    // Draws the map and its title this far from their places, in screen
    // pixels; a fitted map has room for PictureShift::MAX_SHIFT.
    void setShift(const QPoint &shift);

signals:
    // A click of the right button, at this place of the map.
    void menuWanted(const QPointF &position);
    // A click on a locked map, on a node that leads to another map.
    void doorClicked(int id);
    // A click on a locked map, on a mark of the scene, by its place there.
    void markClicked(int mark);

protected:
    // The title fits the map when it is clicked.
    bool eventFilter(QObject *watched, QEvent *event) override;
    // The tool tip is of the node a click would take.
    bool viewportEvent(QEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void drawBackground(QPainter *painter, const QRectF &rect) override;
    void drawForeground(QPainter *painter, const QRectF &rect) override;

private:
    // The cursor of what the mouse does now.
    void showCursor();
    bool isEditable() const;
    // Puts the title to its place, with the shift.
    void placeTitle();
    void placeOverlays();
    void placeUplink();
    void scrollBy(const QPoint &pixels);
    // So near to where the button went down that it is still a click.
    bool isNearPress(const QPoint &position) const;
    // A left click on a locked map.
    void clickAt(const QPointF &position);
    // Puts the window beside its node, inside the view.
    void placeInfo();
    void hideSpot();
    void scrollContentsBy(int dx, int dy) override;

    MapScene *m_scene;
    QLabel *m_title;
    QPoint m_titlePlace;
    QPoint m_uplinkPlace;
    QGridLayout *m_overlays;
    QFrame *m_info;
    QLabel *m_infoText;
    int m_infoNode = NO_NODE;
    // The node framed by showNode(); NO_NODE when none is.
    int m_spotNode = NO_NODE;
    QTimer *m_spotTimer;
    QColor m_flash = Qt::transparent;
    QColor m_frameColor;
    MapEditor *m_editor = nullptr;
    // A button that drags the map is down.
    bool m_panning = false;
    // It has gone farther than the hand shakes in a click.
    bool m_panned = false;
    QPoint m_pannedAt;
    bool m_fitted = true;
    QPoint m_shift;
    // Where the last button went down, in the viewport.
    QPoint m_pressedAt;
};

} // namespace pingala
