#pragma once

#include "networkmap.h"

#include <QDateTime>
#include <QSet>
#include <QTime>

namespace netmon {

// The hours of work, and what is different out of them.
struct ScreenSchedule
{
    // Off: the map is always there.
    bool screensaver = true;
    // As in Qt::DayOfWeek: 1 is Monday.
    QSet<int> workDays{1, 2, 3, 4, 5};
    QTime from{7, 30};
    QTime to{17, 30}; // later than 'from'
    // Out of these hours the map stays this long after the last key or
    // movement of the mouse.
    int idleMinutes = 10;
    // Out of these hours the other nodes are not asked; see restingMap().
    bool onlyRoundTheClock = true;
};
constexpr Range IDLE_MINUTES_RANGE{1, 600};

// The first of January is a holiday.
bool isWorkTime(const ScreenSchedule &schedule, const QDateTime &now);
// Whether the map is to be shown at this time, whatever the user does.
bool isMapTime(const ScreenSchedule &schedule, const QDateTime &now);

} // namespace netmon
