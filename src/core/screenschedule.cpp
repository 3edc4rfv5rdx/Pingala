#include "screenschedule.h"

namespace pingala {

bool isWorkTime(const ScreenSchedule &schedule, const QDateTime &now)
{
    if (schedule.alwaysWork)
        return true;
    const QDate date = now.date();
    if (date.month() == 1 && date.day() == 1)
        return false;
    return schedule.workDays.contains(date.dayOfWeek()) && now.time() >= schedule.from
           && now.time() < schedule.to;
}

bool isMapTime(const ScreenSchedule &schedule, const QDateTime &now)
{
    return !schedule.screensaver || isWorkTime(schedule, now);
}

} // namespace pingala
