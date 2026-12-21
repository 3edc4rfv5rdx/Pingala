#include "pictureshift.h"

#include <QRandomGenerator>

namespace pingala {

namespace {

const int SHIFT_INTERVAL_MS = 60000;
const int GLIDE_MS = 4000;
// A shorter way would leave most of every line where it was.
const int MIN_WAY = PictureShift::MAX_SHIFT / 2;

int randomShift()
{
    return QRandomGenerator::global()->bounded(-PictureShift::MAX_SHIFT,
                                               PictureShift::MAX_SHIFT + 1);
}

} // namespace

PictureShift::PictureShift(QObject *parent)
    : QObject(parent)
{
    m_glide.setDuration(GLIDE_MS);
    m_glide.setEasingCurve(QEasingCurve::InOutSine);
    connect(&m_glide, &QVariantAnimation::valueChanged, this,
            [this](const QVariant &value) { emit shifted(value.toPoint()); });
    m_timer.setInterval(SHIFT_INTERVAL_MS);
    connect(&m_timer, &QTimer::timeout, this, [this] {
        const QPoint current = m_glide.endValue().toPoint();
        m_glide.setStartValue(current);
        m_glide.setEndValue(nextShift(current));
        m_glide.start();
    });
}

void PictureShift::start()
{
    m_timer.start();
}

void PictureShift::stop()
{
    m_timer.stop();
    m_glide.stop();
    m_glide.setStartValue(QPoint());
    m_glide.setEndValue(QPoint());
    emit shifted(QPoint());
}

QPoint PictureShift::nextShift(const QPoint &current)
{
    QPoint next;
    do {
        next = QPoint(randomShift(), randomShift());
    } while ((next - current).manhattanLength() < MIN_WAY);
    return next;
}

} // namespace pingala
