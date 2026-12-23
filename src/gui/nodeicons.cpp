#include "nodeicons.h"

#include <QLineF>

#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace pingala {

namespace {

const double CORNER = 4.0;
// How far the head of an arrow reaches back and to each side.
const double ARROW_HEAD = 6.0;

void addLine(QPainterPath &path, double x1, double y1, double x2, double y2)
{
    path.moveTo(x1, y1);
    path.lineTo(x2, y2);
}

// An arrow along one of the axes, its point at (x2, y2).
void addArrow(QPainterPath &path, double x1, double y1, double x2, double y2)
{
    addLine(path, x1, y1, x2, y2);
    const double length = std::hypot(x2 - x1, y2 - y1);
    const QPointF back = QPointF(x1 - x2, y1 - y2) * (ARROW_HEAD / length);
    const QPointF side(-back.y(), back.x());
    const QPointF point(x2, y2);
    path.moveTo(point + back + side);
    path.lineTo(point);
    path.lineTo(point + back - side);
}

// Radio waves going up from 'center'.
void addWaves(QPainterPath &path, const QPointF &center, std::initializer_list<double> radii)
{
    for (double radius : radii) {
        const QRectF circle(center.x() - radius, center.y() - radius, 2 * radius, 2 * radius);
        path.arcMoveTo(circle, 50);
        path.arcTo(circle, 50, 80);
    }
}

// The usual sign of a router: a circle, two arrows into it and two out.
QPainterPath routerIcon()
{
    QPainterPath path;
    path.addEllipse(QPointF(0, 0), 32, 32);
    addArrow(path, -24, 0, -7, 0);
    addArrow(path, 24, 0, 7, 0);
    addArrow(path, 0, -7, 0, -24);
    addArrow(path, 0, 7, 0, 24);
    return path;
}

// A box with two antennas and waves between them.
QPainterPath wifiRouterIcon()
{
    QPainterPath path;
    path.addRoundedRect(QRectF(-26, 2, 52, 18), CORNER, CORNER);
    addLine(path, -17, 2, -22, -22);
    addLine(path, 17, 2, 22, -22);
    addLine(path, -14, 11, -6, 11);
    addWaves(path, QPointF(0, -4), {9.0, 19.0});
    return path;
}

// The usual sign of a switch: a box with arrows both ways.
QPainterPath switchIcon()
{
    QPainterPath path;
    path.addRoundedRect(QRectF(-29, -17, 58, 34), CORNER, CORNER);
    addArrow(path, -18, -7, 18, -7);
    addArrow(path, 18, 7, -18, 7);
    return path;
}

// A point with waves above it.
QPainterPath accessPointIcon()
{
    const QPointF center(0, 16);
    QPainterPath path;
    path.addEllipse(center, 3, 3);
    addWaves(path, center, {16.0, 29.0, 42.0});
    return path;
}

// A tower: two drive bays and the power button.
QPainterPath serverIcon()
{
    QPainterPath path;
    path.addRoundedRect(QRectF(-17, -29, 34, 58), CORNER, CORNER);
    addLine(path, -8, -18, 8, -18);
    addLine(path, -8, -8, 8, -8);
    path.addEllipse(QPointF(0, 15), 4, 4);
    return path;
}

// A tower holding three machines.
QPainterPath hypervisorIcon()
{
    QPainterPath path;
    path.addRoundedRect(QRectF(-17, -29, 34, 58), CORNER, CORNER);
    for (double top : {-23.0, -9.0, 5.0})
        path.addRect(QRectF(-10, top, 20, 10));
    path.addEllipse(QPointF(0, 22), 3, 3);
    return path;
}

// A smaller tower of dashes: a machine that is not one.
QPainterPath virtualMachineIcon()
{
    const double left = -13;
    const double top = -22;
    const double right = 13;
    const double bottom = 22;
    const double dash = 5;
    const double gap = 4;
    QPainterPath path;
    const auto addDashes = [&](const QPointF &from, const QPointF &to) {
        const double length = QLineF(from, to).length();
        for (double at = 0; at < length; at += dash + gap) {
            const double end = std::min(at + dash, length);
            path.moveTo(from + (to - from) * (at / length));
            path.lineTo(from + (to - from) * (end / length));
        }
    };
    addDashes(QPointF(left, top), QPointF(right, top));
    addDashes(QPointF(right, top), QPointF(right, bottom));
    addDashes(QPointF(right, bottom), QPointF(left, bottom));
    addDashes(QPointF(left, bottom), QPointF(left, top));
    addLine(path, -6, -12, 6, -12);
    addLine(path, -6, -4, 6, -4);
    path.addEllipse(QPointF(0, 12), 3, 3);
    return path;
}

// A tower with a tape cassette, two reels in it.
QPainterPath backupIcon()
{
    QPainterPath path;
    path.addRoundedRect(QRectF(-17, -29, 34, 58), CORNER, CORNER);
    addLine(path, -8, -18, 8, -18);
    addLine(path, -8, -8, 8, -8);
    path.addRect(QRectF(-11, 3, 22, 16));
    path.addEllipse(QPointF(-5, 11), 3, 3);
    path.addEllipse(QPointF(5, 11), 3, 3);
    return path;
}

// A box with three slots of disks, a light beside each.
QPainterPath nasIcon()
{
    QPainterPath path;
    path.addRoundedRect(QRectF(-22, -24, 44, 48), CORNER, CORNER);
    for (double y : {-12.0, 0.0, 12.0}) {
        addLine(path, -14, y, 6, y);
        path.addEllipse(QPointF(13, y), 2, 2);
    }
    return path;
}

// A low board with "iLO" on it: the way to manage a server of its own.
QPainterPath iloIcon()
{
    QPainterPath path = boardIcon(BOARD_HALF_WIDTH);
    path.addEllipse(QPointF(-10, -5), 1.5, 1.5); // i
    addLine(path, -10, -1, -10, 7);
    path.moveTo(-5, -7); // L
    path.lineTo(-5, 7);
    path.lineTo(1, 7);
    path.addEllipse(QPointF(9, 0), 4.5, 7); // O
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

// A wide screen with an indoor antenna.
QPainterPath tvIcon()
{
    QPainterPath path;
    path.addRoundedRect(QRectF(-27, -11, 54, 30), CORNER, CORNER);
    addLine(path, 0, -11, -12, -28);
    addLine(path, 0, -11, 12, -28);
    return path;
}

// A laptop: the screen open over the keyboard.
QPainterPath computerIcon()
{
    QPainterPath path;
    path.addRoundedRect(QRectF(-20, -20, 40, 26), CORNER, CORNER);
    path.moveTo(-20, 6);
    path.lineTo(-28, 16);
    path.lineTo(28, 16);
    path.lineTo(20, 6);
    path.closeSubpath();
    return path;
}

// A box with three dots: anything else.
QPainterPath otherIcon()
{
    QPainterPath path;
    path.addRoundedRect(QRectF(-26, -18, 52, 36), CORNER, CORNER);
    for (double x : {-12.0, 0.0, 12.0})
        path.addEllipse(QPointF(x, 0), 3, 3);
    return path;
}

// A circle with two chevrons pointing left: the way back.
QPainterPath uplinkIcon()
{
    QPainterPath path;
    path.addEllipse(QPointF(0, 0), UPLINK_RADIUS, UPLINK_RADIUS);
    // In parts of the radius.
    const double arm = 0.44 * UPLINK_RADIUS;
    for (double tip : {-0.53, 0.03}) {
        const double x = tip * UPLINK_RADIUS;
        path.moveTo(x + arm, -arm);
        path.lineTo(x, 0);
        path.lineTo(x + arm, arm);
    }
    return path;
}

} // namespace

QPainterPath boardIcon(double halfWidth)
{
    QPainterPath path;
    path.addRoundedRect(QRectF(-halfWidth, -PART_HALF_HEIGHT, 2 * halfWidth,
                               2 * PART_HALF_HEIGHT),
                        CORNER, CORNER);
    return path;
}

QPainterPath nodeIcon(NodeKind kind)
{
    switch (kind) {
    case NodeKind::Router:
        return routerIcon();
    case NodeKind::WifiRouter:
        return wifiRouterIcon();
    case NodeKind::Switch:
        return switchIcon();
    case NodeKind::AccessPoint:
        return accessPointIcon();
    case NodeKind::Server:
        return serverIcon();
    case NodeKind::Internet:
        return internetIcon();
    case NodeKind::Tv:
        return tvIcon();
    case NodeKind::Uplink:
        return uplinkIcon();
    case NodeKind::Computer:
        return computerIcon();
    case NodeKind::Hypervisor:
        return hypervisorIcon();
    case NodeKind::VirtualMachine:
        return virtualMachineIcon();
    case NodeKind::Backup:
        return backupIcon();
    case NodeKind::Nas:
        return nasIcon();
    case NodeKind::Ilo:
        return iloIcon();
    case NodeKind::Interface:
        return boardIcon(BOARD_HALF_WIDTH); // its name is written on it
    case NodeKind::Other:
        break;
    }
    return otherIcon();
}

QList<QPolygonF> nodeBody(NodeKind kind, const QPainterPath &icon)
{
    // The frame of dashes closes nothing.
    if (kind == NodeKind::VirtualMachine)
        return {QPolygonF(icon.boundingRect())};
    QList<QPolygonF> body;
    const QList<QPolygonF> outlines = icon.toSubpathPolygons();
    for (const QPolygonF &outline : outlines) {
        if (outline.isClosed())
            body.append(outline);
    }
    return body;
}

} // namespace pingala
