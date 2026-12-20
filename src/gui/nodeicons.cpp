#include "nodeicons.h"

namespace netmon {

namespace {

const double CORNER = 4.0;

void addLine(QPainterPath &path, double x1, double y1, double x2, double y2)
{
    path.moveTo(x1, y1);
    path.lineTo(x2, y2);
}

// A box with two antennas and its lights.
QPainterPath routerIcon()
{
    QPainterPath path;
    path.addRoundedRect(QRectF(-26, 0, 52, 20), CORNER, CORNER);
    addLine(path, -15, 0, -21, -24);
    addLine(path, 15, 0, 21, -24);
    addLine(path, -16, 10, -8, 10);
    addLine(path, 8, 10, 16, 10);
    return path;
}

// A wide box with a row of ports.
QPainterPath switchIcon()
{
    QPainterPath path;
    path.addRoundedRect(QRectF(-30, -14, 60, 28), CORNER, CORNER);
    for (double x : {-18.0, -6.0, 6.0, 18.0})
        addLine(path, x, -3, x, 5);
    return path;
}

// A point with waves above it.
QPainterPath accessPointIcon()
{
    const QPointF center(0, 16);
    QPainterPath path;
    path.addEllipse(center, 3, 3);
    for (double radius : {16.0, 29.0, 42.0}) {
        const QRectF circle(center.x() - radius, center.y() - radius, 2 * radius, 2 * radius);
        path.arcMoveTo(circle, 50);
        path.arcTo(circle, 50, 80);
    }
    return path;
}

// Three boxes one above another.
QPainterPath serverIcon()
{
    QPainterPath path;
    for (double top : {-27.0, -9.0, 9.0}) {
        path.addRoundedRect(QRectF(-19, top, 38, 18), CORNER, CORNER);
        addLine(path, 6, top + 9, 11, top + 9);
    }
    return path;
}

// A cloud.
QPainterPath internetIcon()
{
    QPainterPath left;
    left.addEllipse(QRectF(-31, -8, 26, 26));
    QPainterPath middle;
    middle.addEllipse(QRectF(-19, -22, 32, 32));
    QPainterPath right;
    right.addEllipse(QRectF(1, -12, 30, 30));
    QPainterPath bottom;
    bottom.addRect(QRectF(-18, 0, 34, 18));
    return left.united(middle).united(right).united(bottom).simplified();
}

// A screen on a stand.
QPainterPath otherIcon()
{
    QPainterPath path;
    path.addRoundedRect(QRectF(-26, -21, 52, 34), CORNER, CORNER);
    addLine(path, 0, 13, 0, 22);
    addLine(path, -12, 22, 12, 22);
    return path;
}

} // namespace

QPainterPath nodeIcon(NodeKind kind)
{
    switch (kind) {
    case NodeKind::Router:
        return routerIcon();
    case NodeKind::Switch:
        return switchIcon();
    case NodeKind::AccessPoint:
        return accessPointIcon();
    case NodeKind::Server:
        return serverIcon();
    case NodeKind::Internet:
        return internetIcon();
    case NodeKind::Other:
        break;
    }
    return otherIcon();
}

} // namespace netmon
