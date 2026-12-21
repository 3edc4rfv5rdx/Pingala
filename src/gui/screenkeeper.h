#pragma once

#include "screenschedule.h"

#include <QElapsedTimer>
#include <QObject>
#include <QPoint>
#include <QTimer>

namespace pingala {

// Decides when the screensaver takes the place of the map: by the schedule,
// and by the keys and the mouse in the windows of the program. What ends the
// screensaver does nothing else.
class ScreenKeeper : public QObject
{
    Q_OBJECT

public:
    explicit ScreenKeeper(const ScreenSchedule &schedule, QObject *parent = nullptr);

    const ScreenSchedule &schedule() const { return m_schedule; }
    void setSchedule(const ScreenSchedule &schedule);

    bool isScreensaverOn() const { return m_on; }
    // As last told by workBegan() and workEnded().
    bool isWorkTime() const { return m_workTime; }
    // At any hour, and with the screensaver off in the settings too; until the
    // user does something or work begins.
    void startScreensaver();

    // Looks what is to be shown at this time, with nothing done by the user
    // for so long. Called by itself every second.
    void check(const QDateTime &now, qint64 idleMs);

signals:
    void screensaverChanged(bool on);
    // The hours of work have begun or ended by the clock, with the screensaver
    // off in the settings too.
    void workBegan();
    void workEnded();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void turn(bool on);
    // Of the key or button that has ended the screensaver, until it is
    // released; true when the event is a part of that.
    bool isRestOfWaking(QEvent *event);

    ScreenSchedule m_schedule;
    bool m_on = false;
    // It was started by the user: the hours of the map do not end it.
    bool m_startedByUser = false;
    bool m_workTime;
    bool m_waking = false;
    // Since the last action of the user; the start of the program is one.
    QElapsedTimer m_idle;
    QPoint m_mouseAt;
    QTimer m_timer;
};

} // namespace pingala
