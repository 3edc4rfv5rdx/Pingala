#include "soundbutton.h"

#include "theme.h"

#include <QPainter>

namespace pingala {

namespace {

const char SPEAKER_SIGN[] = "\U0001F50A";
const double RING_PIXELS = 3.0;
const double HALF_DIAGONAL = 0.70710678; // of a square of side 1

} // namespace

SoundButton::SoundButton(QWidget *parent)
    : QPushButton(parent)
{
    setText(QString::fromUtf8(SPEAKER_SIGN));
}

void SoundButton::setMuted(bool muted)
{
    m_muted = muted;
    update();
}

void SoundButton::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    // Off, it is to be seen from afar.
    const QColor color = m_muted ? stateStyle(NodeState::Degraded).color : color::TEXT;
    const QRectF ring = QRectF(rect()).adjusted(RING_PIXELS, RING_PIXELS, -RING_PIXELS,
                                                -RING_PIXELS);
    painter.setPen(QPen(color, RING_PIXELS));
    painter.drawText(rect(), Qt::AlignCenter, text());
    painter.drawEllipse(ring);
    if (m_muted) {
        // A diameter from the top left to the bottom right.
        const QPointF center = ring.center();
        const QPointF reach(ring.width() / 2 * HALF_DIAGONAL, ring.height() / 2 * HALF_DIAGONAL);
        painter.drawLine(center - reach, center + reach);
    }
}

} // namespace pingala
