#include "mapview.h"

#include "mapeditor.h"
#include "mapscene.h"
#include "pictureshift.h"

#include <QApplication>
#include <QKeyEvent>
#include <QLabel>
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
// whole pixels, and the edge of the map must not fall outside; the rest is for
// the shift.
const double FIT_MARGIN = 4.0 + PictureShift::MAX_SHIFT;

const int TITLE_TEXT_PIXELS = 24;

} // namespace

MapView::MapView(QWidget *parent)
    : QGraphicsView(parent)
    , m_scene(new MapScene(this))
    , m_title(new QLabel(this))
{
    m_title->setTextFormat(Qt::PlainText);
    QFont font = m_title->font();
    font.setPixelSize(TITLE_TEXT_PIXELS);
    font.setBold(true);
    m_title->setFont(font);
    // What is under it can still be clicked.
    m_title->setAttribute(Qt::WA_TransparentForMouseEvents);
    placeTitle();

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

void MapView::setTitle(const QString &title)
{
    m_title->setText(title);
    m_title->adjustSize();
}

void MapView::placeTitle()
{
    m_title->move(QPoint(PictureShift::MAX_SHIFT, PictureShift::MAX_SHIFT) + m_shift);
}

void MapView::setEditor(MapEditor *editor)
{
    if (m_editor)
        disconnect(m_editor, nullptr, this, nullptr);
    m_editor = editor;
    m_panning = false;
    m_scene->setAllAddressesShown(editor != nullptr);
    setDragMode(editor ? QGraphicsView::NoDrag : QGraphicsView::ScrollHandDrag);
    if (editor) {
        connect(editor, &MapEditor::marksChanged, this, [this] { viewport()->update(); });
        connect(editor, &MapEditor::toolChanged, this, &MapView::showToolCursor);
        showToolCursor();
    }
    viewport()->update();
}

void MapView::showToolCursor()
{
    viewport()->setCursor(m_editor->tool() == MapEditor::Tool::Select ? Qt::ArrowCursor
                                                                      : Qt::CrossCursor);
}

void MapView::fitMap()
{
    m_fitted = true;
    const QRectF content = m_scene->contentRect();
    const QSizeF view = viewport()->size();
    if (view.isEmpty())
        return;
    if (content.isEmpty()) {
        resetTransform();
        centerOn(0, 0);
        scrollBy(-m_shift);
        return;
    }
    const double wanted =
        std::min((view.width() - 2 * FIT_MARGIN) / content.width(),
                 (view.height() - 2 * FIT_MARGIN) / content.height());
    const double scale = qBound(MIN_SCALE, wanted, MAX_FIT_SCALE);
    setTransform(QTransform::fromScale(scale, scale));
    centerOn(content.center());
    scrollBy(-m_shift);
}

void MapView::setShift(const QPoint &shift)
{
    const QPoint change = shift - m_shift;
    m_shift = shift;
    scrollBy(-change);
    placeTitle();
}

void MapView::scrollBy(const QPoint &pixels)
{
    horizontalScrollBar()->setValue(horizontalScrollBar()->value() + pixels.x());
    verticalScrollBar()->setValue(verticalScrollBar()->value() + pixels.y());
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
    m_pressedAt = event->pos();
    if (m_editor) {
        if (event->button() == Qt::LeftButton) {
            m_editor->press(mapToScene(event->pos()), 1 / currentScale(), event->modifiers());
        } else {
            m_panning = true;
            m_pannedAt = event->pos();
        }
        return;
    }
    QGraphicsView::mousePressEvent(event);
}

void MapView::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (m_editor && event->button() == Qt::LeftButton)
        m_editor->doubleClick(mapToScene(event->pos()), 1 / currentScale(), event->modifiers());
    else
        mousePressEvent(event);
}

void MapView::mouseReleaseEvent(QMouseEvent *event)
{
    // Not the end of a drag.
    const bool isClick =
        (event->pos() - m_pressedAt).manhattanLength() < QApplication::startDragDistance();
    if (m_editor) {
        if (event->button() == Qt::LeftButton) {
            m_editor->release();
            return;
        }
        m_panning = false;
        if (event->button() == Qt::RightButton && isClick)
            m_editor->openProperties(mapToScene(event->pos()), 1 / currentScale());
        return;
    }
    QGraphicsView::mouseReleaseEvent(event);
    if (event->button() == Qt::LeftButton && isClick)
        m_scene->toggleAddressAt(mapToScene(event->pos()));
}

void MapView::mouseMoveEvent(QMouseEvent *event)
{
    if (m_editor) {
        if (m_panning) {
            scrollBy(m_pannedAt - event->pos());
            m_pannedAt = event->pos();
            m_fitted = false;
        }
        m_editor->move(mapToScene(event->pos()));
        // The view keeps the place under the mouse for the zoom.
        QGraphicsView::mouseMoveEvent(event);
        return;
    }
    const QPoint before(horizontalScrollBar()->value(), verticalScrollBar()->value());
    QGraphicsView::mouseMoveEvent(event);
    // Only a drag scrolls the view here.
    if (QPoint(horizontalScrollBar()->value(), verticalScrollBar()->value()) != before)
        m_fitted = false;
}

void MapView::keyPressEvent(QKeyEvent *event)
{
    if (m_editor && event->key() == Qt::Key_Escape)
        m_editor->cancel();
    else
        QGraphicsView::keyPressEvent(event);
}

void MapView::drawBackground(QPainter *painter, const QRectF &rect)
{
    QGraphicsView::drawBackground(painter, rect);
    if (m_editor)
        m_editor->paintGrid(painter, rect, 1 / currentScale());
}

void MapView::drawForeground(QPainter *painter, const QRectF &rect)
{
    QGraphicsView::drawForeground(painter, rect);
    if (m_editor)
        m_editor->paintMarks(painter, 1 / currentScale());
}

void MapView::resizeEvent(QResizeEvent *event)
{
    QGraphicsView::resizeEvent(event);
    if (m_fitted)
        fitMap();
}

} // namespace netmon
