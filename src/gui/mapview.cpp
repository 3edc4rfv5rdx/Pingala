#include "mapview.h"

#include "mapeditor.h"
#include "mapscene.h"
#include "pictureshift.h"

#include <QApplication>
#include <QGridLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QResizeEvent>
#include <QScrollBar>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

namespace pingala {

namespace {

// Wheel angle of one notch, in the units of QWheelEvent::angleDelta().
const double WHEEL_NOTCH = 120.0;
// Left free on each side of a fitted map, in pixels: the view is scrolled by
// whole pixels, and the edge of the map must not fall outside; the rest is for
// the shift.
const double FIT_MARGIN = 4.0 + PictureShift::MAX_SHIFT;

const int TITLE_TEXT_PIXELS = 24;
const double FRAME_PIXELS = 10.0;

} // namespace

MapView::MapView(QWidget *parent)
    : QGraphicsView(parent)
    , m_scene(new MapScene(this))
    , m_title(new QLabel(this))
    , m_overlays(new QGridLayout(viewport()))
{
    m_title->setTextFormat(Qt::PlainText);
    QFont font = m_title->font();
    font.setPixelSize(TITLE_TEXT_PIXELS);
    font.setBold(true);
    m_title->setFont(font);
    // What is under it can still be clicked.
    m_title->setAttribute(Qt::WA_TransparentForMouseEvents);

    m_overlays->setRowStretch(1, 1);
    placeOverlays();

    setScene(m_scene);
    setRenderHint(QPainter::Antialiasing);
    setFrameShape(QFrame::NoFrame);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    setResizeAnchor(QGraphicsView::AnchorViewCenter);
    showCursor();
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
    placeTitle();
}

void MapView::setTitlePlace(const QPoint &place)
{
    m_titlePlace = place;
    placeTitle();
}

void MapView::placeTitle()
{
    m_title->move(m_titlePlace + m_shift - QPoint(0, m_title->height() / 2));
}

void MapView::addOverlay(QWidget *widget, Qt::Alignment place)
{
    const int row = place & Qt::AlignTop ? 0 : place & Qt::AlignBottom ? 2 : 1;
    m_overlays->addWidget(widget, row, 0, place);
}

void MapView::placeOverlays()
{
    const int margin = PictureShift::MAX_SHIFT;
    m_overlays->setContentsMargins(margin + m_shift.x(), margin + m_shift.y(),
                                   margin - m_shift.x(), margin - m_shift.y());
}

void MapView::setFlash(const QColor &color)
{
    m_flash = color;
    viewport()->update();
}

void MapView::setFrameColor(const QColor &color)
{
    m_frameColor = color;
    viewport()->update();
}

void MapView::setEditor(MapEditor *editor)
{
    m_editor = editor;
    connect(editor, &MapEditor::marksChanged, this, [this] { viewport()->update(); });
}

bool MapView::isEditable() const
{
    return m_editor && !m_editor->isLocked();
}

void MapView::showCursor()
{
    viewport()->setCursor(m_panning ? Qt::ClosedHandCursor : Qt::ArrowCursor);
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
    placeOverlays();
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
    if (event->button() != Qt::LeftButton) {
        m_panning = true;
        m_pannedAt = event->pos();
        showCursor();
    } else if (isEditable()) {
        m_editor->press(mapToScene(event->pos()), 1 / currentScale(), event->modifiers());
    }
}

void MapView::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && isEditable())
        m_editor->doubleClick(mapToScene(event->pos()), 1 / currentScale(), event->modifiers());
    else
        mousePressEvent(event);
}

void MapView::mouseReleaseEvent(QMouseEvent *event)
{
    // Not the end of a drag.
    const bool isClick =
        (event->pos() - m_pressedAt).manhattanLength() < QApplication::startDragDistance();
    if (event->button() == Qt::LeftButton) {
        if (isEditable())
            m_editor->release();
        else if (isClick)
            clickAt(mapToScene(event->pos()));
        return;
    }
    m_panning = false;
    showCursor();
    if (event->button() == Qt::RightButton && isClick)
        emit menuWanted(mapToScene(event->pos()));
}

void MapView::clickAt(const QPointF &position)
{
    const int door = m_scene->doorAt(position);
    if (door != NO_NODE)
        emit doorClicked(door);
    else
        m_scene->toggleAddressAt(position);
}

void MapView::mouseMoveEvent(QMouseEvent *event)
{
    if (m_panning) {
        scrollBy(m_pannedAt - event->pos());
        m_pannedAt = event->pos();
        m_fitted = false;
    }
    if (m_editor)
        m_editor->move(mapToScene(event->pos()));
    // The view keeps the place under the mouse for the zoom.
    QGraphicsView::mouseMoveEvent(event);
}

void MapView::keyPressEvent(QKeyEvent *event)
{
    if (event->key() != Qt::Key_Escape)
        QGraphicsView::keyPressEvent(event);
    else if (!m_editor || !m_editor->cancel())
        event->ignore(); // the window may have a use for it
}

void MapView::drawBackground(QPainter *painter, const QRectF &rect)
{
    QGraphicsView::drawBackground(painter, rect);
    if (m_flash.alpha() > 0)
        painter->fillRect(rect, m_flash);
    if (isEditable())
        m_editor->paintGrid(painter, rect, 1 / currentScale());
}

void MapView::drawForeground(QPainter *painter, const QRectF &rect)
{
    QGraphicsView::drawForeground(painter, rect);
    if (m_editor)
        m_editor->paintMarks(painter, 1 / currentScale());
    if (m_frameColor.isValid()) {
        painter->save();
        painter->resetTransform();
        painter->setBrush(Qt::NoBrush);
        painter->setPen(QPen(m_frameColor, FRAME_PIXELS, Qt::SolidLine, Qt::SquareCap,
                             Qt::MiterJoin));
        const double inside = FRAME_PIXELS / 2;
        painter->drawRect(
            QRectF(viewport()->rect()).adjusted(inside, inside, -inside, -inside));
        painter->restore();
    }
}

void MapView::resizeEvent(QResizeEvent *event)
{
    QGraphicsView::resizeEvent(event);
    if (m_fitted)
        fitMap();
}

} // namespace pingala
