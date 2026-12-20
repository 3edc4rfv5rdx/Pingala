#include "mapview.h"

#include "mapscene.h"

#include <QApplication>
#include <QMouseEvent>
#include <QPainter>
#include <QResizeEvent>
#include <QScrollBar>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

namespace netmon {

namespace {

// Wheel angle of one notch, in the units of QWheelEvent::angleDelta().
const double WHEEL_NOTCH = 120.0;
// Left free on each side of a fitted map, in pixels: the view is scrolled by
// whole pixels, and the edge of the map must not fall outside.
const double FIT_MARGIN = 4.0;

} // namespace

MapView::MapView(QWidget *parent)
    : QGraphicsView(parent)
    , m_scene(new MapScene(this))
{
    setScene(m_scene);
    setRenderHint(QPainter::Antialiasing);
    setFrameShape(QFrame::NoFrame);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    setResizeAnchor(QGraphicsView::AnchorViewCenter);
    setDragMode(QGraphicsView::ScrollHandDrag);
    // Lines keep their width on screen, so an item does not know exactly how
    // much of the map it covers; the whole view is painted instead.
    setViewportUpdateMode(QGraphicsView::FullViewportUpdate);
}

void MapView::setMap(const NetworkMap &map)
{
    m_scene->setMap(map);
    fitMap();
}

void MapView::fitMap()
{
    m_fitted = true;
    const QRectF content = m_scene->contentRect();
    const QSizeF view = viewport()->size();
    if (content.isEmpty() || view.isEmpty())
        return;
    const double wanted =
        std::min((view.width() - 2 * FIT_MARGIN) / content.width(),
                 (view.height() - 2 * FIT_MARGIN) / content.height());
    const double scale = qBound(MIN_SCALE, wanted, MAX_FIT_SCALE);
    setTransform(QTransform::fromScale(scale, scale));
    centerOn(content.center());
}

void MapView::wheelEvent(QWheelEvent *event)
{
    event->accept();
    const int delta = event->angleDelta().y();
    if (delta == 0)
        return;
    const double current = currentScale();
    const double target =
        qBound(MIN_SCALE, current * std::pow(ZOOM_STEP, delta / WHEEL_NOTCH), MAX_SCALE);
    if (qFuzzyCompare(target, current))
        return;
    m_fitted = false;
    scale(target / current, target / current);
}

void MapView::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton)
        m_pressedAt = event->pos();
    QGraphicsView::mousePressEvent(event);
}

void MapView::mouseReleaseEvent(QMouseEvent *event)
{
    QGraphicsView::mouseReleaseEvent(event);
    // A click, not the end of a drag.
    if (event->button() == Qt::LeftButton
        && (event->pos() - m_pressedAt).manhattanLength() < QApplication::startDragDistance())
        m_scene->toggleAddressAt(mapToScene(event->pos()));
}

void MapView::mouseMoveEvent(QMouseEvent *event)
{
    const QPoint before(horizontalScrollBar()->value(), verticalScrollBar()->value());
    QGraphicsView::mouseMoveEvent(event);
    // Only a drag scrolls the view here.
    if (QPoint(horizontalScrollBar()->value(), verticalScrollBar()->value()) != before)
        m_fitted = false;
}

void MapView::resizeEvent(QResizeEvent *event)
{
    QGraphicsView::resizeEvent(event);
    if (m_fitted)
        fitMap();
}

} // namespace netmon
