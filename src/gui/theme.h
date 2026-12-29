#pragma once

#include "nodestate.h"

#include <QColor>
#include <QPalette>
#include <QPen>

class QStyle;

namespace pingala {

// The colours of the program; it has a dark look only.
namespace color {
extern const QColor BACKGROUND;
extern const QColor TEXT;
extern const QColor AREA;
// Of the editor: the lines of the grid, and what is selected.
extern const QColor GRID;
extern const QColor SELECTION;
// The sign of a state that is not certain, unlike the orange of a poor one.
extern const QColor QUESTION;
// The names of the round-the-clock nodes; the drawing keeps the colour of
// the state.
extern const QColor ROUND_THE_CLOCK;
// The addresses of the nodes; no colour of a state.
extern const QColor ADDRESS;
// Behind a message that the monitoring itself does not work.
extern const QColor NO_NETWORK_FRAME;
// What the background flashes with; dark, so that the map stays readable.
extern const QColor FALL_FLASH;
extern const QColor RISE_FLASH;
extern const QColor NO_NETWORK_FLASH;
extern const QColor WARNING_FLASH;
// Around the map while a node that is down is not acknowledged.
extern const QColor FALL_FRAME;
// Behind the text of a field that is wrong; dark, so that it stays readable.
extern const QColor WRONG_FIELD;
} // namespace color

// Widths of the lines on the map, in screen pixels at any zoom; chosen for a
// Full HD screen.
constexpr double LINE_PIXELS = 3.0;
constexpr double THICK_LINE_PIXELS = 6.0;
// Also of a link with nothing wrong, if the settings say so: those that have
// something stand out.
constexpr double THIN_LINE_PIXELS = 1.5;

// The border of what opens over the map: the menus and the window of a node.
constexpr int POPUP_BORDER_PIXELS = 3;

// A line of this width on screen, whatever the zoom.
QPen linePen(const QColor &color, double pixels);

// How a node in a given state is drawn. Its link to the node nearer to the
// root takes the same colour, and the same width unless it is up
// and thin then.
struct StateStyle
{
    QColor color;
    double linePixels = LINE_PIXELS;
    // The drawing is black on a filled square of 'color'.
    bool filled = false;
    // A large one over the drawing.
    bool questionMark = false;
};
// Under maintenance a node that is down gets no square: it is no alarm.
// One with No alarm is blue while it answers and yellow when it is down.
StateStyle stateStyle(NodeState state, bool maintenance = false, bool noAlarm = false);

// The dark palette of the windows.
QPalette darkPalette();

// Fusion with a border round every menu; the caller owns it.
QStyle *createStyle();

} // namespace pingala
