#pragma once

#include "networkmap.h"

#include <QList>
#include <QPainterPath>
#include <QPolygonF>

namespace pingala {

// Every drawing of a node fits into a circle of this radius around (0, 0),
// in map units.
constexpr double ICON_RADIUS = 34.0;
// The circle of the way back from a branch is smaller: it is no device.
constexpr double UPLINK_RADIUS = 14.0;
// The board of an iLO or of an interface: as wide as a server, or as its
// text needs.
constexpr double BOARD_HALF_WIDTH = 17.0;
QPainterPath boardIcon(double halfWidth);

// The drawing of a node of this kind, as lines to be stroked.
QPainterPath nodeIcon(NodeKind kind);
// The insides of the drawing 'icon' of a node of this kind, to be filled so
// that what passes behind the node is not seen through it.
QList<QPolygonF> nodeBody(NodeKind kind, const QPainterPath &icon);

} // namespace pingala
