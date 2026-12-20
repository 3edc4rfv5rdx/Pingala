#include "screenschedule.h"

namespace netmon {

bool isMapTime(const ScreenSchedule &schedule, const QDateTime &now)
{
    if (!schedule.screensaver)
        return true;
    const QDate date = now.date();
    if (date.month() == 1 && date.day() == 1)
        return false;
    return schedule.workDays.contains(date.dayOfWeek()) && now.time() >= schedule.from
           && now.time() < schedule.to;
}

} // namespace netmon
