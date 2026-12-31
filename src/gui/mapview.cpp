#include "mapview.h"

#include "mapeditor.h"
#include "mapscene.h"
#include "pictureshift.h"
#include "theme.h"

#include <QApplication>
#include <QCursor>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHelpEvent>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollBar>
#include <QTimer>
#include <QToolTip>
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
const int INFO_TEXT_PIXELS = 22;
// Between the window and its node, and the edges of the view.
const int INFO_GAP = 12;
const char CLOSE_SIGN[] = "\u00D7"; // a cross
const double FRAME_PIXELS = 10.0;
// The frame of a node gone to, and how long it stays.
const double SPOT_PIXELS = 5.0;
const double SPOT_GAP = 8.0;
const int SPOT_MS = 3000;

} // namespace

MapView::MapView(QWidget *parent)
    : QGraphicsView(parent)
    , m_scene(new MapScene(this))
    , m_title(new QLabel(this))
    , m_overlays(new QGridLayout(viewport()))
    , m_info(new QFrame(viewport()))
    , m_infoText(new QLabel)
    , m_spotTimer(new QTimer(this))
{
    m_spotTimer->setSingleShot(true);
    m_spotTimer->setInterval(SPOT_MS);
    connect(m_spotTimer, &QTimer::timeout, this, &MapView::hideSpot);

    // A plain frame the colour of the texts, seen on the dark map.
    m_info->setObjectName(QStringLiteral("nodeInfo"));
    m_info->setStyleSheet(QStringLiteral("#nodeInfo { background-color: palette(window);"
                                         " border: %1px solid %2; border-radius: 6px; }")
                              .arg(POPUP_BORDER_PIXELS)
                              .arg(color::TEXT.name()));
    m_info->setAutoFillBackground(true);
    // A click on it is not one on the node under it.
    m_info->setAttribute(Qt::WA_NoMousePropagation);
    QHBoxLayout *infoLayout = new QHBoxLayout(m_info);
    m_infoText->setTextFormat(Qt::RichText);
    QPushButton *close = new QPushButton(QString::fromUtf8(CLOSE_SIGN));
    close->setFocusPolicy(Qt::NoFocus); // the keys stay with the map
    for (QWidget *widget : {static_cast<QWidget *>(m_infoText), static_cast<QWidget *>(close)}) {
        QFont font = widget->font();
        font.setPixelSize(INFO_TEXT_PIXELS);
        widget->setFont(font);
    }
    const int side = close->sizeHint().height();
    close->setFixedSize(side, side);
    infoLayout->addWidget(m_infoText);
    infoLayout->addWidget(close, 0, Qt::AlignTop);
    connect(close, &QPushButton::clicked, this, &MapView::hideInfo);
    m_info->hide();

    m_title->setTextFormat(Qt::PlainText);
    QFont font = m_title->font();
    font.setPixelSize(TITLE_TEXT_PIXELS);
    font.setBold(true);
    m_title->setFont(font);
    // A click on it fits the map.
    m_title->setCursor(Qt::PointingHandCursor);
    m_title->installEventFilter(this);
    m_title->setToolTip(tr("Fit"));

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
    hideInfo();
    hideSpot();
    m_scene->setMap(map);
    fitMap();
}

void MapView::showNode(int id)
{
    const QRectF body = m_scene->nodeBody(id);
    if (body.isEmpty())
        return;
    hideInfo();
    m_fitted = false;
    centerOn(body.center());
    scrollBy(-m_shift);
    placeUplink();
    m_spotNode = id;
    m_spotTimer->start();
    viewport()->update();
}

void MapView::hideSpot()
{
    m_spotTimer->stop();
    m_spotNode = NO_NODE;
    viewport()->update();
}

void MapView::redrawMap(const NetworkMap &map)
{
    m_scene->setMap(map);
    placeUplink();
}

bool MapView::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_title && event->type() == QEvent::MouseButtonRelease
        && static_cast<QMouseEvent *>(event)->button() == Qt::LeftButton) {
        fitMap();
        return true;
    }
    if (watched == m_title && event->type() == QEvent::LanguageChange)
        m_title->setToolTip(tr("Fit"));
    return QGraphicsView::eventFilter(watched, event);
}

bool MapView::viewportEvent(QEvent *event)
{
    if (event->type() != QEvent::ToolTip)
        return QGraphicsView::viewportEvent(event);
    const QHelpEvent *help = static_cast<QHelpEvent *>(event);
    const int mark = m_scene->markAt(mapToScene(help->pos()));
    if (mark >= 0 && !viewport()->childAt(help->pos())) {
        QToolTip::showText(help->globalPos(), m_scene->markTip(mark), viewport());
        return true;
    }
    // Nothing of the nodes under a window or a button.
    const int node = viewport()->childAt(help->pos())
                         ? NO_NODE
                         : m_scene->nodeAt(mapToScene(help->pos()));
    // It goes away when the mouse leaves the drawing.
    QToolTip::showText(help->globalPos(), m_scene->nodeText(node), viewport(),
                       mapFromScene(m_scene->nodeBody(node)).boundingRect());
    return true;
}

void MapView::refreshInfo()
{
    if (m_infoNode == NO_NODE)
        return;
    const QString text = m_scene->nodeText(m_infoNode);
    if (text.isEmpty()) { // the node is gone
        hideInfo();
        return;
    }
    if (text != m_infoText->text()) {
        m_infoText->setText(text);
        m_info->adjustSize();
    }
    placeInfo();
}

void MapView::hideInfo()
{
    m_infoNode = NO_NODE;
    m_info->hide();
}

void MapView::placeInfo()
{
    if (m_infoNode == NO_NODE)
        return;
    const QRect node = mapFromScene(m_scene->nodeBounds(m_infoNode)).boundingRect();
    const QSize size = m_info->size();
    // Right of the node, or left of it when there is no room.
    int x = node.right() + INFO_GAP;
    if (x + size.width() > viewport()->width() - INFO_GAP)
        x = node.left() - INFO_GAP - size.width();
    x = std::clamp(x, INFO_GAP, std::max(INFO_GAP, viewport()->width() - size.width() - INFO_GAP));
    const int y = std::clamp(node.top(), INFO_GAP,
                             std::max(INFO_GAP, viewport()->height() - size.height() - INFO_GAP));
    m_info->move(x, y);
}

void MapView::scrollContentsBy(int dx, int dy)
{
    QGraphicsView::scrollContentsBy(dx, dy);
    placeUplink();
    placeInfo();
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

void MapView::setUplinkPlace(const QPoint &place)
{
    m_uplinkPlace = place;
    placeUplink();
}

void MapView::placeUplink()
{
    const QRectF rect = m_scene->uplinkRect();
    if (rect.isNull())
        return;
    const QPointF corner =
        viewportTransform().inverted().map(QPointF(m_uplinkPlace + m_shift));
    const QPointF position = corner - rect.topLeft();
    // A map with a node beyond the limits could not be saved.
    const double most = MAX_COORDINATE;
    const QPointF place(std::clamp(position.x(), -most, most),
                        std::clamp(position.y(), -most, most));
    m_scene->placeUplink(place);
    if (m_editor)
        m_editor->placeUplink(place);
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
    // The way back has a strip of its own on the left.
    const QRectF content =
        m_scene->contentRect().adjusted(-m_scene->uplinkRect().width(), 0, 0, 0);
    const QSizeF view = viewport()->size();
    if (view.isEmpty())
        return;
    if (m_scene->contentRect().isEmpty()) {
        resetTransform();
        centerOn(0, 0);
        scrollBy(-m_shift);
        placeUplink();
        return;
    }
    const double wanted =
        std::min((view.width() - 2 * FIT_MARGIN) / content.width(),
                 (view.height() - 2 * FIT_MARGIN) / content.height());
    const double scale = qBound(MIN_SCALE, wanted, MAX_FIT_SCALE);
    setTransform(QTransform::fromScale(scale, scale));
    centerOn(content.center());
    scrollBy(-m_shift);
    placeUplink();
    placeInfo();
}

void MapView::setShift(const QPoint &shift)
{
    const QPoint change = shift - m_shift;
    m_shift = shift;
    scrollBy(-change);
    placeUplink();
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
    // What is under the pointer comes to the middle, and the pointer with it.
    const QPointF under = mapToScene(event->position().toPoint());
    scale(target / current, target / current);
    centerOn(under);
    scrollBy(-m_shift);
    placeUplink();
    QCursor::setPos(viewport()->mapToGlobal(mapFromScene(under)));
    placeInfo();
}

void MapView::mousePressEvent(QMouseEvent *event)
{
    m_pressedAt = event->pos();
    if (event->button() != Qt::LeftButton) {
        m_panning = true;
        m_panned = false;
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

bool MapView::isNearPress(const QPoint &position) const
{
    return (position - m_pressedAt).manhattanLength() < QApplication::startDragDistance();
}

void MapView::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        if (isEditable())
            m_editor->release();
        else if (isNearPress(event->pos()))
            clickAt(mapToScene(event->pos()));
        return;
    }
    m_panning = false;
    showCursor();
    if (event->button() == Qt::RightButton && !m_panned && isNearPress(event->pos()))
        emit menuWanted(mapToScene(event->pos()));
}

void MapView::clickAt(const QPointF &position)
{
    const int mark = m_scene->markAt(position);
    if (mark >= 0) {
        emit markClicked(mark);
        return;
    }
    const int door = m_scene->doorAt(position);
    if (door != NO_NODE) {
        emit doorClicked(door);
        return;
    }
    const int node = m_scene->nodeAt(position);
    // A second click on the node of the window closes it.
    if (node == NO_NODE || node == m_infoNode) {
        hideInfo();
        return;
    }
    m_infoNode = node;
    m_infoText->clear(); // said anew
    refreshInfo();
    m_info->show();
    m_info->raise();
}

void MapView::mouseMoveEvent(QMouseEvent *event)
{
    // A menu opened by the press, as that of the speaker, takes the release:
    // with no button held the map is let go.
    if (m_panning && !(event->buttons() & ~Qt::LeftButton)) {
        m_panning = false;
        showCursor();
    }
    m_panned = m_panned || (m_panning && !isNearPress(event->pos()));
    if (m_panning && m_panned) {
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
    // QGraphicsView would scroll the map by the arrow and page keys.
    if (event->key() != Qt::Key_Escape)
        event->ignore();
    else if (m_info->isVisible())
        hideInfo();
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
    const QRectF spot = m_scene->nodeBody(m_spotNode);
    if (!spot.isEmpty()) {
        const double pixel = 1 / currentScale();
        const double gap = SPOT_GAP * pixel;
        painter->save();
        painter->setBrush(Qt::NoBrush);
        painter->setPen(QPen(color::SELECTION, SPOT_PIXELS * pixel));
        painter->drawRoundedRect(spot.adjusted(-gap, -gap, gap, gap), gap, gap);
        painter->restore();
    }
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
    else
        placeUplink();
}

} // namespace pingala
