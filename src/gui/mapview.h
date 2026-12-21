#pragma once

#include "networkmap.h"

#include <QColor>
#include <QGraphicsView>

class QLabel;
class QGridLayout;

namespace pingala {

class MapEditor;
class MapScene;

// Shows the map. It is kept fitted to the window until the user zooms it or
// drags it with the right or the middle button; fitMap() fits it again. A
// click on a node shows its address, and another one hides it; on a door of
// the scene it goes to another map instead.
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
    // Written over the map, in the left top corner.
    void setTitle(const QString &title);
    // The middle of the left edge of the title.
    void setTitlePlace(const QPoint &place);
    // Puts the widget over the map, at this edge or corner or in the middle; it moves
    // with the shift. The view takes it.
    void addOverlay(QWidget *widget, Qt::Alignment place);

    // Laid over the background of the map; may be transparent.
    void setFlash(const QColor &color);
    // Along the edges; an invalid colour for none.
    void setFrameColor(const QColor &color);

    // The left button is the editor's while the map is not locked.
    void setEditor(MapEditor *editor);

public slots:
    void fitMap();
    // Draws the map and its title this far from their places, in screen
    // pixels; a fitted map has room for PictureShift::MAX_SHIFT.
    void setShift(const QPoint &shift);

signals:
    // A click of the right button, at this place of the map.
    void menuWanted(const QPointF &position);
    // A click on a locked map, on a node that leads to another map.
    void doorClicked(int id);

protected:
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
    void scrollBy(const QPoint &pixels);
    // A left click on a locked map.
    void clickAt(const QPointF &position);

    MapScene *m_scene;
    QLabel *m_title;
    QPoint m_titlePlace;
    QGridLayout *m_overlays;
    QColor m_flash = Qt::transparent;
    QColor m_frameColor;
    MapEditor *m_editor = nullptr;
    // The map is being dragged.
    bool m_panning = false;
    QPoint m_pannedAt;
    bool m_fitted = true;
    QPoint m_shift;
    // Where the last button went down, in the viewport.
    QPoint m_pressedAt;
};

} // namespace pingala
