#include "mapitems.h"

#include "nodeicons.h"
#include "statetext.h"
#include "theme.h"

#include <QFontMetricsF>
#include <QPainter>
#include <QStringList>

namespace netmon {

namespace {

// Text sizes, in map units.
const int NAME_SIZE = 18;
const int HOST_SIZE = 15;
// Room is left for a time of answer this long.
const double LONGEST_RTT_MS = 88888.0;
const int LABEL_SIZE = 14;
const int TITLE_SIZE = 20;
const int QUESTION_SIZE = 30;

// The gap between the drawing and the text under it, around a text with a
// background, and between a frame and its title.
const double TEXT_GAP = 4.0;
// A link ends this far from the centre of a node of the usual size.
const double LINK_GAP = DISC_RADIUS + 4.0;
const double AREA_CORNER = 10.0;
// Lines keep their width on screen at any zoom, so zoomed out they cover more
// map units than their width; the bounds leave this much for them.
const double LINE_MARGIN = 16.0;

// On the circle of a node that is likely down the drawing gives way to the
// question mark above it.
const double SMALL_ICON_SCALE = 0.75;
const double SMALL_ICON_SHIFT = 12.0;
const QRectF DISC_QUESTION_RECT(-20, -DISC_RADIUS, 40, 30);
// Beside the drawing of a node not known yet.
const QRectF SIDE_QUESTION_RECT(ICON_RADIUS, -ICON_RADIUS - 6, 24, 36);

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
void drawText(QPainter *painter, const QRectF &rect, const QString &text, const QFont &font)
{
    if (text.isEmpty())
        return;
    painter->fillRect(rect, color::BACKGROUND);
    painter->setFont(font);
    painter->setPen(color::TEXT);
    painter->drawText(rect, Qt::AlignCenter | Qt::TextSingleLine, text);
}

} // namespace

NodeItem::NodeItem(const MapNode &node)
    : m_icon(nodeIcon(node.kind))
    , m_name(node.name)
    , m_host(node.host)
    , m_note(node.note)
    , m_state(initialState(node))
{
    setPos(node.position);

    m_nameRect = textSize(m_name, mapFont(NAME_SIZE, true));
    m_nameRect.moveCenter(QPointF(0, DISC_RADIUS + TEXT_GAP + m_nameRect.height() / 2));
    m_hostRect = textSize(m_host, mapFont(HOST_SIZE, false));
    m_hostRect.moveCenter(QPointF(0, m_nameRect.bottom() + m_hostRect.height() / 2));

    if (!m_host.isEmpty()) {
        m_rttRect = textSize(StateText::milliseconds(LONGEST_RTT_MS), mapFont(HOST_SIZE, true));
        m_rttRect.moveCenter(QPointF(0, m_hostRect.bottom() + m_rttRect.height() / 2));
    }

    const QRectF disc(-DISC_RADIUS, -DISC_RADIUS, 2 * DISC_RADIUS, 2 * DISC_RADIUS);
    m_bounds = (disc | SIDE_QUESTION_RECT | m_nameRect | m_hostRect | m_rttRect)
                   .adjusted(-LINE_MARGIN, -LINE_MARGIN, LINE_MARGIN, LINE_MARGIN);
}

void NodeItem::setState(NodeState state)
{
    if (state == m_state)
        return;
    m_state = state;
    update();
}

void NodeItem::setAddressShown(bool shown)
{
    if (shown == m_addressShown)
        return;
    m_addressShown = shown;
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
    for (const QString &text : {m_host, m_note}) {
        if (!text.isEmpty())
            lines.append(text.toHtmlEscaped());
    }
    lines.append(StateText::name(m_state) + QLatin1String(", ")
                 + StateText::duration(stats.stateAgeMs));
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
    const StateStyle style = stateStyle(m_state);
    const QColor drawing = style.disc ? QColor(Qt::black) : style.color;

    if (style.disc) {
        painter->setPen(Qt::NoPen);
        painter->setBrush(style.color);
        painter->drawEllipse(QPointF(0, 0), DISC_RADIUS, DISC_RADIUS);
    }
    if (style.questionMark) {
        painter->setFont(mapFont(QUESTION_SIZE, true));
        painter->setPen(drawing);
        painter->drawText(style.disc ? DISC_QUESTION_RECT : SIDE_QUESTION_RECT, Qt::AlignCenter,
                          QStringLiteral("?"));
    }

    painter->save();
    if (style.disc && style.questionMark) {
        painter->translate(0, SMALL_ICON_SHIFT);
        painter->scale(SMALL_ICON_SCALE, SMALL_ICON_SCALE);
    }
    painter->setPen(linePen(drawing, style.linePixels));
    painter->setBrush(Qt::NoBrush);
    painter->drawPath(m_icon);
    painter->restore();

    drawText(painter, m_nameRect, m_name, mapFont(NAME_SIZE, true));
    if (m_addressShown)
        drawText(painter, m_hostRect, m_host, mapFont(HOST_SIZE, false));
    // With no address shown the time of answer takes its place. Its patch is
    // as wide as the text of now: m_rttRect would cut a link beside it.
    const QFont rttFont = mapFont(HOST_SIZE, true);
    QRectF rttRect = textSize(m_rtt, rttFont);
    rttRect.moveCenter(m_rttRect.center());
    rttRect.moveTop(m_addressShown ? m_rttRect.top() : m_nameRect.bottom());
    drawText(painter, rttRect, m_rtt, rttFont);
}

LinkItem::LinkItem(const QPointF &from, const QPointF &to, const QString &label, double scale)
    : m_label(label)
    , m_labelFont(mapFont(qRound(LABEL_SIZE * scale), false))
{
    const double gap = LINK_GAP * scale;
    const QLineF whole(from, to);
    const double length = whole.length();
    if (length > 2 * gap) {
        m_line = QLineF(whole.pointAt(gap / length), whole.pointAt(1 - gap / length));
        m_labelRect = textSize(m_label, m_labelFont);
        m_labelRect.moveCenter(whole.center());
        m_bounds = (QRectF(m_line.p1(), m_line.p2()).normalized()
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

void LinkItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget)
{
    Q_UNUSED(option);
    Q_UNUSED(widget);
    if (m_line.isNull())
        return;
    const StateStyle style = stateStyle(m_state);
    painter->setPen(linePen(style.color, style.linePixels));
    painter->drawLine(m_line);
    drawText(painter, m_labelRect, m_label, m_labelFont);
}

AreaItem::AreaItem(const MapArea &area, double scale)
    : m_frame(area.rect)
    , m_title(area.title)
    , m_titleFont(mapFont(qRound(TITLE_SIZE * scale), true))
{
    m_titleRect = textSize(m_title, m_titleFont);
    // Standing on the upper edge of the frame, outside it.
    m_titleRect.moveBottomLeft(m_frame.topLeft() - QPointF(0, TEXT_GAP));
    m_bounds = (m_frame | m_titleRect)
                   .adjusted(-LINE_MARGIN, -LINE_MARGIN, LINE_MARGIN, LINE_MARGIN);
}

void AreaItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget)
{
    Q_UNUSED(option);
    Q_UNUSED(widget);
    painter->setPen(linePen(color::AREA, LINE_PIXELS));
    painter->setBrush(Qt::NoBrush);
    painter->drawRoundedRect(m_frame, AREA_CORNER, AREA_CORNER);
    drawText(painter, m_titleRect, m_title, m_titleFont);
}

} // namespace netmon
