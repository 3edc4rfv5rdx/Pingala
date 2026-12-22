#include "toggleswitch.h"

#include <QFocusEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPalette>

namespace pingala {

namespace {

const double BORDER_PIXELS = 2.0;
// With the focus of the keyboard; one that is on has no other border.
const double FOCUS_BORDER_PIXELS = 4.0;
// Between the knob and the edge of the switch.
const double KNOB_GAP = 6.0;
// Of the width to the height.
const double WIDTH_RATIO = 1.9;
// How much darker one that is on is when it cannot be changed.
const int DISABLED_PERCENT = 170;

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
    return QSize(qRound(height * WIDTH_RATIO), height);
}

bool ToggleSwitch::hitButton(const QPoint &position) const
{
    return rect().contains(position);
}

void ToggleSwitch::focusInEvent(QFocusEvent *event)
{
    // Back in the window, it is as it was.
    if (event->reason() != Qt::ActiveWindowFocusReason)
        m_focusByKey = event->reason() == Qt::TabFocusReason
                       || event->reason() == Qt::BacktabFocusReason;
    QCheckBox::focusInEvent(event);
}

void ToggleSwitch::mousePressEvent(QMouseEvent *event)
{
    m_focusByKey = false;
    QCheckBox::mousePressEvent(event);
    update();
}

void ToggleSwitch::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    // Of a switch that is disabled, when it is.
    const QColor ink = palette().color(QPalette::WindowText);
    const bool showsFocus = hasFocus() && m_focusByKey;
    const double border = showsFocus ? FOCUS_BORDER_PIXELS : isChecked() ? 0 : BORDER_PIXELS;
    const QColor on = palette().color(QPalette::Highlight);
    if (!isChecked())
        painter.setBrush(palette().color(QPalette::Base));
    else
        painter.setBrush(isEnabled() ? on : on.darker(DISABLED_PERCENT));
    painter.setPen(border > 0 ? QPen(ink, border) : QPen(Qt::NoPen));
    const QRectF body(rect());
    const QRectF line = body.adjusted(border / 2, border / 2, -border / 2, -border / 2);
    painter.drawRoundedRect(line, line.height() / 2, line.height() / 2);

    const double side = body.height() - 2 * KNOB_GAP;
    const double left = isChecked() ? body.right() - KNOB_GAP - side : body.left() + KNOB_GAP;
    painter.setPen(Qt::NoPen);
    painter.setBrush(ink);
    painter.drawEllipse(QRectF(left, body.top() + KNOB_GAP, side, side));
}

} // namespace pingala
