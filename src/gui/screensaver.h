#pragma once

#include <QList>
#include <QPainterPath>
#include <QPolygonF>
#include <QTimer>
#include <QWidget>

namespace pingala {

// A closed Bezier curve that drifts over black and goes through all the
// colours. Moves only while it is visible.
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
    void advance();

    // Places of the points, the newest first; as parts of the width and the
    // height of the window, from 0 to 1.
    QList<QPolygonF> m_trail;
    // Of each point, in one step.
    QPolygonF m_speeds;
    // From 0 to 1.
    double m_hue = 0;
    QTimer m_timer;
};

} // namespace pingala
