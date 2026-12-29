#include "mapitems.h"

#include "mapedit.h"
#include "nodeicons.h"
#include "statetext.h"
#include "theme.h"

#include <QFontMetricsF>
#include <QPainter>
#include <QPen>
#include <QStringList>
#include <QTransform>

#include <algorithm>
#include <cmath>
#include <limits>

namespace pingala {

namespace {

// Text sizes, in map units.
const int NAME_SIZE = 18;
// Of the name and the time of answer inside a pill.
const int PILL_TEXT_SIZE = 15;
const int HOST_SIZE = 15;
// Of the square of a node that is down.
const double SQUARE_CORNER = 6.0;
// Between the name on a board and its sides.
const double BOARD_PADDING = 6.0;
// Below the drawing of a part, as around other drawings.
const double PART_MARGIN = SQUARE_HALF - ICON_RADIUS;
// Room is left for a time of answer this long.
const double LONGEST_RTT_MS = 88888.0;
const int LABEL_SIZE = 14;
const int TITLE_SIZE = 20;

// The gap between the drawing and the text under it, around a text with a
// background, and between a frame and its title.
const double TEXT_GAP = 4.0;
// A link ends this far short of the body of a node of the usual size.
const double LINK_GAP = 3.0;
// The arrow in the place of a link to the way back: its length, and how far
// the sides of its head reach along it and across.
const double ARROW_LENGTH = 20.0;
const double ARROW_HEAD = 8.0;
const double AREA_CORNER = 10.0;
// The stub of a mark, and the room round the name in its tag.
const double MARK_STUB = 18.0;
const double MARK_PADDING = 8.0;
// The radius of the opening in the frame of an area where a link crosses it.
const double FRAME_GAP = 8.0;
// The pill of a node leading to a branch: lower than the drawings, and at
// least this large.
const double PILL_HEIGHT = 1.25 * ICON_RADIUS;
const double PILL_MIN_WIDTH = 1.25 * SQUARE_HALF;
// Lines keep their width on screen at any zoom, so zoomed out they cover more
// map units than their width; the bounds leave this much for them.
const double LINE_MARGIN = 16.0;

// The badge of a shortcut, in the upper right corner of its square: its side
// and the arrow in it, up and to the right.
const double BADGE_SIDE = 18.0;
const double BADGE_CORNER = 3.0;
const double BADGE_LINE = 2.0;
const double BADGE_ARROW_REACH = 4.5;
const double BADGE_ARROW_HEAD = 6.0;

// A sign over a drawing has a black edge, which keeps it apart from the lines
// under it.
const double SIGN_EDGE = 3.0;
// How much darker the square of an alarm is while it is dim.
const int DIM_PERCENT = 250;
const double QUESTION_HEIGHT = 1.4 * ICON_RADIUS;
// Up and to the right, to leave more of the drawing seen.
const QPointF QUESTION_PLACE(8, -8);
// The middle of the wrench of a node under maintenance.
const QPointF MAINTENANCE_PLACE(23, 15);
// Its height at the left end of a pill, where it stands above the text.
const double PILL_MAINTENANCE_Y = -26.0;

QFont mapFont(int size, bool bold)
{
    QFont font;
    font.setPixelSize(size);
    font.setBold(bold);
    return font;
}

// The room a line of text takes, with its left top corner at (0, 0); null for
// no text.
QRectF textSize(const QString &text, const QFont &font)
{
    if (text.isEmpty())
        return QRectF();
    const QFontMetricsF metrics(font);
    return QRectF(0, 0, metrics.horizontalAdvance(text) + 2 * TEXT_GAP, metrics.height());
}

// One line of text on a patch of the background, so that a line crossing it
// does not spoil it.
void drawText(QPainter *painter, const QRectF &rect, const QString &text, const QFont &font,
              const QColor &ink = color::TEXT)
{
    if (text.isEmpty() || rect.isNull())
        return;
    painter->fillRect(rect, color::BACKGROUND);
    painter->setFont(font);
    painter->setPen(ink);
    painter->drawText(rect, Qt::AlignCenter | Qt::TextSingleLine, text);
}

// Of the same height in any font.
QPainterPath questionSign()
{
    QPainterPath text;
    text.addText(QPointF(0, 0), mapFont(qRound(QUESTION_HEIGHT), true), QStringLiteral("?"));
    const QRectF bounds = text.boundingRect();
    if (bounds.isEmpty())
        return text;
    const double scale = QUESTION_HEIGHT / bounds.height();
    return QTransform::fromScale(scale, scale)
        .map(text.translated(-bounds.center()))
        .translated(QUESTION_PLACE);
}

// A wrench with its jaw up and to the right.
QPainterPath maintenanceSign()
{
    QPainterPath head;
    head.addEllipse(QPointF(0, -11), 10, 10);
    QPainterPath jaw;
    jaw.addRect(QRectF(-3.5, -22, 7, 12));
    QPainterPath handle;
    handle.addRoundedRect(QRectF(-4, -5, 8, 26), 4, 4);
    return QTransform()
        .translate(MAINTENANCE_PLACE.x(), MAINTENANCE_PLACE.y())
        .rotate(45)
        .map(head.subtracted(jaw).united(handle));
}

// The mark of a shortcut at the upper right corner of 'square'.
void drawShortcutBadge(QPainter *painter, const QRectF &square)
{
    const QRectF badge(square.right() - BADGE_SIDE, square.top(), BADGE_SIDE, BADGE_SIDE);
    painter->setPen(QPen(Qt::black, BADGE_LINE));
    painter->setBrush(color::TEXT);
    painter->drawRoundedRect(badge, BADGE_CORNER, BADGE_CORNER);
    const QPointF tip = badge.center() + QPointF(BADGE_ARROW_REACH, -BADGE_ARROW_REACH);
    painter->drawLine(badge.center() + QPointF(-BADGE_ARROW_REACH, BADGE_ARROW_REACH), tip);
    painter->drawPolyline(QPolygonF({tip - QPointF(BADGE_ARROW_HEAD, 0), tip,
                                     tip + QPointF(0, BADGE_ARROW_HEAD)}));
}

void drawSign(QPainter *painter, const QPainterPath &sign, const QColor &color)
{
    // Half of the line falls under the sign itself.
    painter->strokePath(sign, QPen(Qt::black, 2 * SIGN_EDGE, Qt::SolidLine, Qt::RoundCap,
                                   Qt::RoundJoin));
    painter->fillPath(sign, color);
}

QFont pillFont()
{
    return mapFont(PILL_TEXT_SIZE, true);
}

// The room the longest time of answer takes inside a pill.
QRectF pillRttSize()
{
    return textSize(StateText::milliseconds(LONGEST_RTT_MS), pillFont());
}

double pillScale(const MapNode &node)
{
    return node.pillPercent / 100.0;
}

QRectF scaled(const QRectF &rect, double scale)
{
    return QRectF(rect.topLeft() * scale, rect.size() * scale);
}

// The pill around the name and, for a node with an address, the time of
// answer under it; centred at (0, 0).
QRectF pillRect(const MapNode &node)
{
    const QRectF name = textSize(node.name, pillFont());
    const QRectF rtt = node.host.isEmpty() ? QRectF() : pillRttSize();
    const double width =
        std::max(PILL_MIN_WIDTH, std::max(name.width(), rtt.width()) + PILL_HEIGHT);
    const double height = std::max(PILL_HEIGHT, name.height() + rtt.height());
    return scaled(QRectF(-width / 2, -height / 2, width, height), pillScale(node));
}

QFont labelFont(double scale)
{
    return mapFont(qRound(LABEL_SIZE * scale), false);
}

QFont titleFont(double scale)
{
    return mapFont(qRound(TITLE_SIZE * scale), true);
}

// The title of an area along one axis: where it begins when it takes 'size'
// between 'start' and 'end' of the frame, and the other way round.
double titleStart(int place, double start, double end, double size)
{
    if (place == PLACE_BEFORE)
        return start - TEXT_GAP - size;
    if (place == PLACE_AFTER)
        return end + TEXT_GAP;
    const double room = end - start - size - 2 * TEXT_GAP;
    return start + TEXT_GAP + room * place / PLACE_RANGE.most;
}

// 'share' is a part of the whole way, from 0 to 1.
int placeOf(double share)
{
    return qRound(std::clamp(share, 0.0, 1.0) * PLACE_RANGE.most);
}

int titlePlace(double wanted, double start, double end, double size)
{
    // Outside once its middle is.
    const double middle = wanted + size / 2;
    if (middle < start)
        return PLACE_BEFORE;
    if (middle > end)
        return PLACE_AFTER;
    const double room = end - start - size - 2 * TEXT_GAP;
    // With no room inside it only stands at the beginning.
    return room > 0 ? placeOf((wanted - start - TEXT_GAP) / room) : PLACE_RANGE.least;
}

double lengthOf(const QList<QPointF> &path)
{
    double length = 0;
    for (const QLineF &piece : piecesOf(path))
        length += piece.length();
    return length;
}

// The way the middle of a label can go without leaving the line, from 'start'
// to 'end' along it; a point when the line is too short for it.
struct LabelWay
{
    double start;
    double end;
};

LabelWay labelWay(const QList<QPointF> &visible, const QSizeF &label)
{
    // Half of what the label takes of a piece going so.
    const auto halfOn = [&label](const QLineF &piece) {
        const double length = piece.length();
        return length > 0 ? (std::abs(piece.dx()) * label.width()
                             + std::abs(piece.dy()) * label.height())
                                / (2 * length)
                          : 0.0;
    };
    const QList<QLineF> pieces = piecesOf(visible);
    const double length = lengthOf(visible);
    return {std::min(halfOn(pieces.first()), length / 2),
            length - std::min(halfOn(pieces.last()), length / 2)};
}

QPointF pointAlong(const QList<QPointF> &path, double way)
{
    for (const QLineF &piece : piecesOf(path)) {
        const double length = piece.length();
        if (length > 0 && way <= length)
            return piece.pointAt(way / length);
        way -= length;
    }
    return path.last();
}

// Drawn as a board: a part, or an interface even alone.
bool isBoard(const MapNode &node)
{
    return node.partOf != NO_NODE || node.kind == NodeKind::Interface;
}

QFont boardFont()
{
    return mapFont(HOST_SIZE, true);
}

// As wide as a server, or as the name written on it needs.
double boardHalfWidth(const MapNode &node)
{
    if (node.kind != NodeKind::Interface)
        return BOARD_HALF_WIDTH;
    const double text = textSize(node.name, boardFont()).width() / 2;
    return std::max(BOARD_HALF_WIDTH, text + BOARD_PADDING);
}

} // namespace

QRectF nodeDrawingRect(const MapNode &node)
{
    if (node.branch != NO_BRANCH)
        return pillRect(node);
    if (isBoard(node)) {
        const double half = std::max(SQUARE_HALF, boardHalfWidth(node) + PART_MARGIN);
        return QRectF(-half, -PART_HALF_HEIGHT, 2 * half, 2 * PART_HALF_HEIGHT + PART_MARGIN);
    }
    // With as much around it as other drawings have.
    const double half =
        node.kind == NodeKind::Uplink ? UPLINK_RADIUS + SQUARE_HALF - ICON_RADIUS : SQUARE_HALF;
    return QRectF(-half, -half, 2 * half, 2 * half);
}

namespace {

// How far from the centre the body drawn by 'icon' reaches in the direction of
// 'unit': to the outermost line there, or, where the ray passes between the
// lines, to the frame round them all.
double bodyReach(const QPainterPath &icon, const QPointF &unit)
{
    const QLineF ray(QPointF(0, 0), unit * (4 * ICON_RADIUS));
    double reach = 0;
    const QList<QPolygonF> outlines = icon.toSubpathPolygons();
    for (const QPolygonF &outline : outlines) {
        for (int i = 1; i < int(outline.size()); ++i) {
            QPointF at;
            if (ray.intersects(QLineF(outline.at(i - 1), outline.at(i)), &at)
                == QLineF::BoundedIntersection)
                reach = std::max(reach, std::hypot(at.x(), at.y()));
        }
    }
    if (reach > 0)
        return reach;
    const QRectF frame = icon.boundingRect();
    const double across = unit.x() > 0 ? frame.right() / unit.x()
                          : unit.x() < 0 ? frame.left() / unit.x()
                                         : 4 * ICON_RADIUS;
    const double down = unit.y() > 0 ? frame.bottom() / unit.y()
                        : unit.y() < 0 ? frame.top() / unit.y()
                                       : 4 * ICON_RADIUS;
    return std::max(0.0, std::min(across, down));
}

// How far from the centre of the node a link going off in 'direction' begins,
// at the usual size: at its body, or on the edge of a pill.
double linkGap(const MapNode &node, const QPointF &direction)
{
    const double length = std::hypot(direction.x(), direction.y());
    if (length <= 0)
        return 0;
    if (node.branch == NO_BRANCH) {
        const QPainterPath icon =
            isBoard(node) ? boardIcon(boardHalfWidth(node)) : nodeIcon(node.kind);
        return bodyReach(icon, direction / length) + LINK_GAP;
    }
    const QRectF pill = pillRect(node);
    const double radius = pill.height() / 2;
    // Half of the straight part between the round ends.
    const double straight = pill.width() / 2 - radius;
    const double across = std::abs(direction.x()) / length;
    const double up = std::abs(direction.y()) / length;
    if (up > 0 && across * radius / up <= straight)
        return radius / up;
    // Through the round end, a circle around (straight, 0).
    const double along = across * straight;
    return along + std::sqrt(along * along - straight * straight + radius * radius);
}

// The line without its first 'gap'; empty when nothing is left.
QList<QPointF> withoutStart(QList<QPointF> path, double gap)
{
    while (path.size() > 1) {
        const QLineF piece(path.at(0), path.at(1));
        const double length = piece.length();
        if (length > gap) {
            path[0] = piece.pointAt(gap / length);
            return path;
        }
        gap -= length;
        path.removeFirst();
    }
    return {};
}

QList<QPointF> shortened(QList<QPointF> path, double fromGap, double toGap)
{
    path = withoutStart(path, fromGap);
    std::reverse(path.begin(), path.end());
    path = withoutStart(path, toGap);
    std::reverse(path.begin(), path.end());
    return path;
}

} // namespace

QList<QLineF> piecesOf(const QList<QPointF> &path)
{
    QList<QLineF> pieces;
    for (int i = 1; i < int(path.size()); ++i)
        pieces.append(QLineF(path.at(i - 1), path.at(i)));
    return pieces;
}

QList<QPointF> visibleLink(const NetworkMap &map, const MapLink &link)
{
    const QList<QPointF> path = linkPath(map, link);
    if (path.isEmpty())
        return path;
    const MapNode &start = map.nodes.at(nodeIndex(map, link.from));
    const MapNode &end = map.nodes.at(nodeIndex(map, link.to));
    const double scale = map.itemScale();
    return shortened(path, linkGap(start, path.at(1) - path.first()) * scale,
                     linkGap(end, path.at(path.size() - 2) - path.last()) * scale);
}

QList<QPointF> uplinkArrow(const NetworkMap &map, const MapNode &node)
{
    // Over a part stands its whole.
    const int whole = nodeIndex(map, node.partOf);
    if (whole >= 0)
        return uplinkArrow(map, map.nodes.at(whole));
    const QPointF up(0, -1);
    const double gap = linkGap(node, up);
    const double scale = map.itemScale();
    return {node.position + up * gap * scale,
            node.position + up * (gap + ARROW_LENGTH) * scale};
}

QRectF linkLabelRect(const MapLink &link, const QList<QPointF> &visible, double scale)
{
    if (visible.isEmpty() || link.label.isEmpty())
        return QRectF();
    QRectF rect = textSize(link.label, labelFont(scale));
    const LabelWay way = labelWay(visible, rect.size());
    rect.moveCenter(pointAlong(
        visible, way.start + (way.end - way.start) * link.labelPlace / PLACE_RANGE.most));
    return rect;
}

void placeLinkLabel(MapLink &link, const QList<QPointF> &visible, double scale,
                    const QPointF &corner)
{
    if (visible.isEmpty())
        return;
    QRectF rect = linkLabelRect(link, visible, scale);
    rect.moveTopLeft(corner);
    // How far along the line its point nearest to the text is.
    double nearest = -1;
    double along = 0;
    double before = 0;
    for (const QLineF &piece : piecesOf(visible)) {
        const QPointF whole = piece.p2() - piece.p1();
        const double square = QPointF::dotProduct(whole, whole);
        if (square <= 0)
            continue;
        const double share = std::clamp(
            QPointF::dotProduct(rect.center() - piece.p1(), whole) / square, 0.0, 1.0);
        const double distance = QLineF(rect.center(), piece.pointAt(share)).length();
        if (nearest < 0 || distance < nearest) {
            nearest = distance;
            along = before + share * piece.length();
        }
        before += piece.length();
    }
    const LabelWay way = labelWay(visible, rect.size());
    if (way.end > way.start)
        link.labelPlace = placeOf((along - way.start) / (way.end - way.start));
}

QRectF areaTitleRect(const MapArea &area, double scale)
{
    if (area.title.isEmpty())
        return QRectF();
    QRectF rect = textSize(area.title, titleFont(scale));
    rect.moveTo(titleStart(area.titleX, area.rect.left(), area.rect.right(), rect.width()),
                titleStart(area.titleY, area.rect.top(), area.rect.bottom(), rect.height()));
    return rect;
}

void placeAreaTitle(MapArea &area, double scale, const QPointF &corner)
{
    const QSizeF size = areaTitleRect(area, scale).size();
    area.titleX = titlePlace(corner.x(), area.rect.left(), area.rect.right(), size.width());
    area.titleY = titlePlace(corner.y(), area.rect.top(), area.rect.bottom(), size.height());
    // Above or below the frame it does not go round the corner.
    if (area.titleY == PLACE_BEFORE || area.titleY == PLACE_AFTER)
        area.titleX = qBound(PLACE_RANGE.least, area.titleX, PLACE_RANGE.most);
}

NodeItem::NodeItem(const MapNode &node, int parts)
    : m_icon(nodeIcon(node.kind))
    , m_name(node.name)
    , m_host(node.host)
    , m_note(node.note)
    , m_state(initialState(node))
    , m_shown(m_state)
    , m_maintenance(node.maintenance)
    , m_noAlarm(node.noAlarm)
    , m_roundTheClock(node.roundTheClock)
    , m_shortcut(node.isShortcut())
{
    setPos(node.position);

    const QRectF drawing = nodeDrawingRect(node);
    if (isBoard(node)) {
        // Half of the body of another node, or an interface alone: the name
        // of an interface is on the board, the rest in the tool tip.
        m_square = drawing;
        m_isPart = node.partOf != NO_NODE;
        if (node.kind == NodeKind::Interface) {
            m_icon = boardIcon(boardHalfWidth(node));
            m_boardText = m_name;
        }
        m_body = nodeBody(node.kind, m_icon);
    } else if (node.branch != NO_BRANCH) {
        // The name and the time of answer inside, the address under it.
        m_pill = drawing;
        m_pillScale = pillScale(node);
        m_nameRect = textSize(m_name, pillFont());
        if (!m_host.isEmpty())
            m_rttRect = pillRttSize();
        const double top = -(m_nameRect.height() + m_rttRect.height()) / 2;
        m_nameRect.moveCenter(QPointF(0, top + m_nameRect.height() / 2));
        if (!m_host.isEmpty())
            m_rttRect.moveCenter(QPointF(0, m_nameRect.bottom() + m_rttRect.height() / 2));
        m_nameRect = scaled(m_nameRect, m_pillScale);
        m_rttRect = scaled(m_rttRect, m_pillScale);
        m_textTop = placeNote(m_pill.bottom() + TEXT_GAP);
        m_hostRect = textSize(m_host, mapFont(HOST_SIZE, false));
        m_hostRect.moveCenter(QPointF(0, m_textTop + m_hostRect.height() / 2));
    } else {
        m_body = nodeBody(node.kind, m_icon);
        // That of a node with a part ends where the part begins.
        m_square = drawing;
        const double partTop = drawingBottom(node.kind);
        if (parts > 0)
            m_square.setBottom(partTop);
        // Right under the square of a node that is down, or under its part.
        const double bottom =
            parts > 0 ? partTop + parts * 2 * PART_HALF_HEIGHT + PART_MARGIN : drawing.bottom();
        m_nameRect = textSize(m_name, mapFont(NAME_SIZE, true));
        m_nameRect.moveCenter(QPointF(0, bottom + m_nameRect.height() / 2));
        m_textTop = placeNote(m_nameRect.bottom());
        // Over the lower part of the drawing, so that nothing under it moves
        // when it is shown.
        m_hostRect = textSize(m_host, mapFont(HOST_SIZE, false));
        m_hostRect.moveCenter(QPointF(0, m_nameRect.top() - m_hostRect.height() / 2));
        // Parts take that place: the address goes under them, and the other
        // texts make way for it while it is shown.
        m_addressUnderParts = parts > 0 && !m_host.isEmpty();
        if (m_addressUnderParts)
            m_hostRect.moveTop(m_nameRect.top());
        if (!m_host.isEmpty()) {
            m_rttRect = textSize(StateText::milliseconds(LONGEST_RTT_MS),
                                 mapFont(HOST_SIZE, true));
            m_rttRect.moveCenter(QPointF(0, m_textTop + m_rttRect.height() / 2));
        }
    }

    m_bounds = (drawing | m_nameRect | m_noteRect | m_hostRect | m_rttRect)
                   .adjusted(-LINE_MARGIN, -LINE_MARGIN, LINE_MARGIN, LINE_MARGIN);
    setStats(NodeStats()); // the tool tip, before anything is known
}

QRectF NodeItem::drawnRect() const
{
    return m_bounds.adjusted(LINE_MARGIN, LINE_MARGIN, -LINE_MARGIN, -LINE_MARGIN);
}

QRectF NodeItem::bodyOnMap() const
{
    return mapRectToScene(m_pill.isNull() ? m_square : m_pill);
}

double NodeItem::distanceTo(const QPointF &position) const
{
    double nearest = std::numeric_limits<double>::infinity();
    for (const QRectF &rect :
         {bodyOnMap(), mapRectToScene(m_nameRect), mapRectToScene(m_noteRect),
          mapRectToScene(m_rttRect)}) {
        if (rect.isEmpty())
            continue;
        const QPointF inside(std::clamp(position.x(), rect.left(), rect.right()),
                             std::clamp(position.y(), rect.top(), rect.bottom()));
        nearest = std::min(nearest, QLineF(position, inside).length());
    }
    return nearest;
}

double NodeItem::placeNote(double top)
{
    m_noteRect = textSize(m_note, mapFont(HOST_SIZE, false));
    if (m_noteRect.isNull())
        return top;
    m_noteRect.moveCenter(QPointF(0, top + m_noteRect.height() / 2));
    return m_noteRect.bottom();
}

void NodeItem::setState(NodeState state, NodeState shown)
{
    if (state == m_state && shown == m_shown)
        return;
    m_state = state;
    m_shown = shown;
    update();
}

void NodeItem::setAddressShown(bool shown)
{
    if (shown == m_addressShown)
        return;
    m_addressShown = shown;
    if (m_addressUnderParts) {
        prepareGeometryChange();
        const double shift = shown ? m_hostRect.height() : -m_hostRect.height();
        m_nameRect.translate(0, shift);
        if (!m_noteRect.isNull())
            m_noteRect.translate(0, shift);
        m_rttRect.translate(0, shift);
        // The time of answer is the lowest of all, either way.
        m_bounds.setBottom(m_bounds.bottom() + shift);
    }
    update();
}

void NodeItem::setDim(bool dim)
{
    if (dim == m_dim)
        return;
    m_dim = dim;
    update();
}

void NodeItem::setStats(const NodeStats &stats)
{
    const bool answers = m_state == NodeState::Up || m_state == NodeState::Degraded;
    // After a single miss the last time known stays.
    const QString rtt = !answers            ? QString()
                        : stats.lastRtt < 0 ? m_rtt
                                            : StateText::milliseconds(stats.lastRtt);
    if (rtt != m_rtt) {
        m_rtt = rtt;
        update();
    }

    QStringList lines = {QLatin1String("<b>") + m_name.toHtmlEscaped() + QLatin1String("</b>")};
    for (const QString &text : {m_origin, m_host, m_note}) {
        if (!text.isEmpty())
            lines.append(text.toHtmlEscaped().replace(QLatin1Char('\n'), QLatin1String("<br>")));
    }
    lines.append(StateText::name(m_state) + QLatin1String(", ")
                 + StateText::duration(stats.stateAgeMs));
    if (m_maintenance)
        lines.append(StateText::maintenance());
    if (m_noAlarm)
        lines.append(StateText::noAlarm());
    if (m_roundTheClock)
        lines.append(StateText::roundTheClock());
    if (stats.averageRtt >= 0)
        lines.append(StateText::times(stats.minRtt, stats.averageRtt, stats.maxRtt));
    if (stats.lastRtt >= 0 || stats.lossPercent > 0)
        lines.append(StateText::losses(stats.lossPercent));
    setToolTip(lines.join(QLatin1String("<br>")));
}

void NodeItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget)
{
    Q_UNUSED(option);
    Q_UNUSED(widget);
    const StateStyle style = stateStyle(m_shown, m_maintenance, m_noAlarm);
    const QColor drawing = style.filled ? QColor(Qt::black) : style.color;
    const QColor fill = m_dim ? style.color.darker(DIM_PERCENT) : style.color;
    const QColor nameInk = m_roundTheClock ? color::ROUND_THE_CLOCK : color::TEXT;
    // The signs stand at the ends of a pill.
    QPointF questionShift;
    QPointF maintenanceShift;

    if (!m_pill.isNull()) {
        // Filled, so that the links under it end at its edge.
        painter->setPen(linePen(style.color, style.linePixels));
        painter->setBrush(style.filled ? fill : color::BACKGROUND);
        const double corner = m_pill.height() / 2;
        painter->drawRoundedRect(m_pill, corner, corner);
        // The texts grow with the pill exactly, not by whole sizes of a font.
        painter->save();
        painter->scale(m_pillScale, m_pillScale);
        painter->setFont(pillFont());
        painter->setPen(style.filled ? QColor(Qt::black) : nameInk);
        painter->drawText(scaled(m_nameRect, 1 / m_pillScale),
                          Qt::AlignCenter | Qt::TextSingleLine, m_name);
        painter->setPen(style.filled ? QColor(Qt::black) : color::TEXT);
        painter->drawText(scaled(m_rttRect, 1 / m_pillScale),
                          Qt::AlignCenter | Qt::TextSingleLine, m_rtt);
        painter->restore();
        questionShift = QPointF(m_pill.right() - QUESTION_PLACE.x(), 0);
        maintenanceShift = QPointF(m_pill.left(), PILL_MAINTENANCE_Y) - MAINTENANCE_PLACE;
    } else {
        if (style.filled) {
            painter->setPen(Qt::NoPen);
            painter->setBrush(fill);
            painter->drawRoundedRect(m_square, SQUARE_CORNER, SQUARE_CORNER);
        } else {
            // The links under the node end at its body.
            painter->setPen(Qt::NoPen);
            painter->setBrush(color::BACKGROUND);
            for (const QPolygonF &outline : std::as_const(m_body))
                painter->drawPolygon(outline);
        }
        painter->setPen(linePen(drawing, style.linePixels));
        painter->setBrush(Qt::NoBrush);
        painter->drawPath(m_icon);
        if (!m_boardText.isEmpty()) {
            painter->setFont(boardFont());
            painter->setPen(drawing);
            painter->drawText(m_icon.boundingRect(), Qt::AlignCenter | Qt::TextSingleLine,
                              m_boardText);
        }
        drawText(painter, m_nameRect, m_name, mapFont(NAME_SIZE, true), nameInk);
    }
    if (style.questionMark)
        drawSign(painter, questionSign().translated(questionShift), color::QUESTION);
    // Over the question mark, which reaches into its corner.
    if (m_shortcut)
        drawShortcutBadge(painter, m_square);
    if (m_maintenance)
        drawSign(painter, maintenanceSign().translated(maintenanceShift), color::TEXT);
    drawText(painter, m_noteRect, m_note, mapFont(HOST_SIZE, false));
    if (m_addressShown)
        drawText(painter, m_hostRect, m_host, mapFont(HOST_SIZE, false), color::ADDRESS);
    if (!m_pill.isNull() || m_rttRect.isNull())
        return;
    // Its patch is as wide as the text of now: m_rttRect would cut a link
    // beside it.
    const QFont rttFont = mapFont(HOST_SIZE, true);
    QRectF rttRect = textSize(m_rtt, rttFont);
    rttRect.moveCenter(m_rttRect.center());
    drawText(painter, rttRect, m_rtt, rttFont);
}

MarkItem::MarkItem(const QString &text, double offset, double scale)
    : m_text(text)
    , m_font(mapFont(qRound(HOST_SIZE * scale), true))
{
    const QRectF room = textSize(text, m_font);
    const double height = room.height() + TEXT_GAP * scale;
    m_tag = QRectF(MARK_STUB * scale, offset - height / 2,
                   room.width() + 2 * MARK_PADDING * scale, height);
    m_bounds = m_tag.united(QRectF(0, 0, 1, 1))
                   .adjusted(-LINE_MARGIN, -LINE_MARGIN, LINE_MARGIN, LINE_MARGIN);
}

void MarkItem::setState(NodeState state)
{
    if (state == m_state)
        return;
    m_state = state;
    update();
}

void MarkItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget)
{
    Q_UNUSED(option);
    Q_UNUSED(widget);
    const StateStyle style = stateStyle(m_state);
    painter->setPen(linePen(style.color, THIN_LINE_PIXELS));
    painter->drawLine(QPointF(0, 0), QPointF(m_tag.left(), m_tag.center().y()));
    painter->setPen(linePen(style.color, LINE_PIXELS));
    painter->setBrush(style.filled ? style.color : color::BACKGROUND);
    painter->drawRoundedRect(m_tag, m_tag.height() / 2, m_tag.height() / 2);
    painter->setFont(m_font);
    painter->setPen(style.filled ? QColor(Qt::black) : color::TEXT);
    painter->drawText(m_tag, Qt::AlignCenter | Qt::TextSingleLine, m_text);
}

LinkItem::LinkItem(const QList<QPointF> &visible, const MapLink &link, double scale,
                   const QList<QRectF> &passed, Look look)
    : m_look(look)
    , m_path(visible)
    , m_label(look == Look::Arrow ? QString() : link.label)
    , m_labelFont(labelFont(scale))
{
    for (const QRectF &rect : passed)
        m_passed.addRect(rect);
    if (!m_path.isEmpty()) {
        if (m_look == Look::Arrow) {
            const double side = ARROW_HEAD * scale;
            m_head.moveTo(m_path.last() + QPointF(-side, side));
            m_head.lineTo(m_path.last());
            m_head.lineTo(m_path.last() + QPointF(side, side));
        } else {
            m_labelRect = linkLabelRect(link, m_path, scale);
        }
        m_bounds = (QPolygonF(m_path).boundingRect()
                        .adjusted(-LINE_MARGIN, -LINE_MARGIN, LINE_MARGIN, LINE_MARGIN))
                   | m_labelRect;
    }
}

void LinkItem::setState(NodeState state)
{
    if (state == m_state)
        return;
    m_state = state;
    update();
}

void LinkItem::setThinWhenUp(bool thin)
{
    m_thinWhenUp = thin;
    update();
}

void LinkItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget)
{
    Q_UNUSED(option);
    Q_UNUSED(widget);
    if (m_path.isEmpty())
        return;
    const StateStyle style = stateStyle(m_state, false, m_noAlarm);
    const bool thin = m_look == Look::Thin || (m_thinWhenUp && m_state == NodeState::Up);
    QPen pen = linePen(style.color, thin ? THIN_LINE_PIXELS : style.linePixels);
    if (m_passed.isEmpty()) {
        painter->setPen(pen);
        painter->drawPolyline(m_path.constData(), int(m_path.size()));
        painter->setBrush(Qt::NoBrush);
        painter->drawPath(m_head);
    } else {
        QPainterPath outside;
        outside.addRect(m_bounds);
        painter->save();
        painter->setClipPath(outside.subtracted(m_passed), Qt::IntersectClip);
        painter->setPen(pen);
        painter->drawPolyline(m_path.constData(), int(m_path.size()));
        painter->restore();
        painter->save();
        painter->setClipPath(m_passed, Qt::IntersectClip);
        pen.setStyle(Qt::DashLine);
        painter->setPen(pen);
        painter->drawPolyline(m_path.constData(), int(m_path.size()));
        painter->restore();
    }
    drawText(painter, m_labelRect, m_label, m_labelFont);
}

QList<QPointF> frameCrossings(const QRectF &frame, const QLineF &line)
{
    const QList<QLineF> edges = {QLineF(frame.topLeft(), frame.topRight()),
                                 QLineF(frame.topRight(), frame.bottomRight()),
                                 QLineF(frame.bottomRight(), frame.bottomLeft()),
                                 QLineF(frame.bottomLeft(), frame.topLeft())};
    QList<QPointF> result;
    for (const QLineF &edge : edges) {
        QPointF point;
        if (line.intersects(edge, &point) == QLineF::BoundedIntersection
            && !result.contains(point))
            result.append(point);
    }
    return result;
}

QList<QRectF> passedAreas(const NetworkMap &map, const MapLink &link,
                          const QList<QPointF> &visible)
{
    QList<QRectF> result;
    if (visible.isEmpty())
        return result;
    const MapNode *from = nullptr;
    const MapNode *to = nullptr;
    for (const MapNode &node : map.nodes) {
        if (node.id == link.from)
            from = &node;
        else if (node.id == link.to)
            to = &node;
    }
    if (from == nullptr || to == nullptr)
        return result;
    const QList<QLineF> pieces = piecesOf(visible);
    for (const MapArea &area : map.areas) {
        if (area.rect.contains(from->position) || area.rect.contains(to->position))
            continue;
        const bool crosses =
            std::any_of(pieces.cbegin(), pieces.cend(), [&area](const QLineF &piece) {
                return !frameCrossings(area.rect, piece).isEmpty();
            });
        if (crosses)
            result.append(area.rect);
    }
    return result;
}

AreaItem::AreaItem(const MapArea &area, const QList<QLineF> &lines, double scale)
    : m_frame(area.rect)
    , m_bounds(m_frame.adjusted(-LINE_MARGIN, -LINE_MARGIN, LINE_MARGIN, LINE_MARGIN))
{
    m_clip.addRect(m_bounds);
    const double gap = FRAME_GAP * scale;
    QPainterPath holes;
    for (const QLineF &line : lines) {
        for (const QPointF &point : frameCrossings(m_frame, line))
            holes.addEllipse(point, gap, gap);
    }
    if (!holes.isEmpty())
        m_clip = m_clip.subtracted(holes);
}

void AreaItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget)
{
    Q_UNUSED(option);
    Q_UNUSED(widget);
    painter->setClipPath(m_clip, Qt::IntersectClip);
    painter->setPen(linePen(color::AREA, LINE_PIXELS));
    painter->setBrush(Qt::NoBrush);
    painter->drawRoundedRect(m_frame, AREA_CORNER, AREA_CORNER);
}

AreaTitleItem::AreaTitleItem(const MapArea &area, double scale)
    : m_title(area.title)
    , m_font(titleFont(scale))
    , m_rect(areaTitleRect(area, scale))
{
}

void AreaTitleItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *option,
                          QWidget *widget)
{
    Q_UNUSED(option);
    Q_UNUSED(widget);
    drawText(painter, m_rect, m_title, m_font);
}

} // namespace pingala
