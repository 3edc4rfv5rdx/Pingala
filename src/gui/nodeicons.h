#pragma once

#include "networkmap.h"

#include <QPainterPath>

namespace pingala {

// Every drawing of a node fits into a circle of this radius around (0, 0),
// in map units.
constexpr double ICON_RADIUS = 34.0;
// Half of the height of the board of an iLO; it stands right under a server
// as its part, see PART_SHIFT.
constexpr double ILO_HALF_HEIGHT = 12.0;

// The drawing of a node of this kind, as lines to be stroked.
QPainterPath nodeIcon(NodeKind kind);

} // namespace pingala
