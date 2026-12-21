#include "screensaver.h"

#include "theme.h"

#include <QPainter>
#include <QRandomGenerator>
#include <QTransform>

#include <cmath>

namespace pingala {

namespace {

const int STEP_MS = 40;
const int SHAPE_COUNT = 2;
const int POINT_COUNT = 5;
// Each shape is followed by its own fading copies, so many steps apart.
const int COPY_COUNT = 8;
const int COPY_STEPS = 10;
// Parts of the window in one step: across it in half a minute to a minute.
const double MIN_SPEED = 0.0007;
const double MAX_SPEED = 0.0014;
// Around the colours in about two minutes.
const double HUE_STEP = 0.0003;
const double SATURATION = 0.8;

double randomSpeed()
{
    QRandomGenerator *random = QRandomGenerator::global();
    const double speed = MIN_SPEED + random->generateDouble() * (MAX_SPEED - MIN_SPEED);
    return random->bounded(2) ? speed : -speed;
}

// Moves the coordinate and turns it back at the edges.
void advanceWithin(double &place, double &speed)
{
    place += speed;
    if (place < 0 || place > 1) {
        speed = place < 0 ? std::abs(speed) : -std::abs(speed);
        place = qBound(0.0, place, 1.0);
    }
}

} // namespace

Screensaver::Screensaver(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_OpaquePaintEvent);
    setCursor(Qt::BlankCursor);
    QRandomGenerator *random = QRandomGenerator::global();
    for (int i = 0; i < SHAPE_COUNT; ++i) {
        Shape shape;
        QPolygonF points;
        for (int j = 0; j < POINT_COUNT; ++j) {
            points.append(QPointF(random->generateDouble(), random->generateDouble()));
            shape.speeds.append(QPointF(randomSpeed(), randomSpeed()));
        }
        shape.trail.append(points);
        shape.hue = double(i) / SHAPE_COUNT;
        m_shapes.append(shape);
    }
    connect(&m_timer, &QTimer::timeout, this, &Screensaver::advance);
}

QPainterPath Screensaver::closedCurve(const QPolygonF &points)
{
    QPainterPath path;
    const int count = int(points.size());
    if (count < 3)
        return path;
    // From the middle of one side to that of the next, bent to the corner.
    path.moveTo((points.last() + points.first()) / 2);
    for (int i = 0; i < count; ++i)
        path.quadTo(points.at(i), (points.at(i) + points.at((i + 1) % count)) / 2);
    path.closeSubpath();
    return path;
}

void Screensaver::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    m_timer.start(STEP_MS);
}

void Screensaver::hideEvent(QHideEvent *event)
{
    QWidget::hideEvent(event);
    m_timer.stop();
}

void Screensaver::advance()
{
    for (Shape &shape : m_shapes) {
        QPolygonF points = shape.trail.first();
        for (int i = 0; i < points.size(); ++i) {
            advanceWithin(points[i].rx(), shape.speeds[i].rx());
            advanceWithin(points[i].ry(), shape.speeds[i].ry());
        }
        shape.trail.prepend(points);
        while (shape.trail.size() > (COPY_COUNT - 1) * COPY_STEPS + 1)
            shape.trail.removeLast();
        shape.hue = std::fmod(shape.hue + HUE_STEP, 1.0);
    }
    update();
}

void Screensaver::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.fillRect(rect(), Qt::black);
    painter.setRenderHint(QPainter::Antialiasing);
    const QTransform toWindow = QTransform::fromScale(width(), height());
    for (const Shape &shape : m_shapes) {
        // The newest one over its copies.
        for (int copy = COPY_COUNT - 1; copy >= 0; --copy) {
            const int age = copy * COPY_STEPS;
            if (age >= shape.trail.size())
                continue;
            const QColor color = QColor::fromHsvF(
                float(shape.hue), float(SATURATION), float(COPY_COUNT - copy) / COPY_COUNT);
            painter.setPen(linePen(color, LINE_PIXELS));
            painter.drawPath(closedCurve(toWindow.map(shape.trail.at(age))));
        }
    }
}

} // namespace pingala
