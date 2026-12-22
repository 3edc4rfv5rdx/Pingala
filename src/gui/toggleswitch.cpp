#include "toggleswitch.h"

#include <QPainter>
#include <QPalette>

namespace pingala {

namespace {

// Around the switch, for the ring that shows the focus of the keyboard.
const int FOCUS_ROOM = 4;
const double RING_PIXELS = 1.5;
const double BORDER_PIXELS = 2.0;
// Between the knob and the edge of the switch.
const double KNOB_GAP = 5.0;
// Of the width to the height.
const double WIDTH_RATIO = 1.9;
// How much darker one that is on is when it cannot be changed.
const int DISABLED_PERCENT = 170;

void drawPill(QPainter &painter, const QRectF &rect)
{
    painter.drawRoundedRect(rect, rect.height() / 2, rect.height() / 2);
}

} // namespace

ToggleSwitch::ToggleSwitch(QWidget *parent)
    : QCheckBox(parent)
{
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
}

QSize ToggleSwitch::sizeHint() const
{
    // As high as a line of the text beside it.
    const int height = fontMetrics().height();
    return QSize(qRound(height * WIDTH_RATIO) + 2 * FOCUS_ROOM, height + 2 * FOCUS_ROOM);
}

bool ToggleSwitch::hitButton(const QPoint &position) const
{
    return rect().contains(position);
}

void ToggleSwitch::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    // Of a switch that is disabled, when it is.
    const QColor ink = palette().color(QPalette::WindowText);
    if (hasFocus()) {
        const double half = RING_PIXELS / 2;
        painter.setPen(QPen(ink, RING_PIXELS));
        painter.setBrush(Qt::NoBrush);
        drawPill(painter, QRectF(rect()).adjusted(half, half, -half, -half));
    }

    const QRectF body =
        QRectF(rect()).adjusted(FOCUS_ROOM, FOCUS_ROOM, -FOCUS_ROOM, -FOCUS_ROOM);
    if (isChecked()) {
        const QColor fill = palette().color(QPalette::Highlight);
        painter.setPen(Qt::NoPen);
        painter.setBrush(isEnabled() ? fill : fill.darker(DISABLED_PERCENT));
        drawPill(painter, body);
    } else {
        const double half = BORDER_PIXELS / 2;
        painter.setPen(QPen(ink, BORDER_PIXELS));
        painter.setBrush(palette().color(QPalette::Base));
        drawPill(painter, body.adjusted(half, half, -half, -half));
    }

    const double side = body.height() - 2 * KNOB_GAP;
    const double left = isChecked() ? body.right() - KNOB_GAP - side : body.left() + KNOB_GAP;
    painter.setPen(Qt::NoPen);
    painter.setBrush(ink);
    painter.drawEllipse(QRectF(left, body.top() + KNOB_GAP, side, side));
}

} // namespace pingala
