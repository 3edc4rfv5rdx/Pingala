#pragma once

#include <QList>
#include <QPainterPath>
#include <QPolygonF>
#include <QTimer>
#include <QWidget>

namespace pingala {

// Closed Bezier curves that drift and change their colour over black. Moves
// only while it is visible.
class Screensaver : public QWidget
{
    Q_OBJECT

public:
    explicit Screensaver(QWidget *parent = nullptr);

    // A smooth closed curve drawn along the points.
    static QPainterPath closedCurve(const QPolygonF &points);

protected:
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;
    void paintEvent(QPaintEvent *event) override;

private:
    struct Shape
    {
        // Places of the points, the newest first; as parts of the width and
        // the height of the window, from 0 to 1.
        QList<QPolygonF> trail;
        // Of each point, in one step.
        QPolygonF speeds;
        // From 0 to 1.
        double hue;
    };

    void advance();

    QList<Shape> m_shapes;
    QTimer m_timer;
};

} // namespace pingala
