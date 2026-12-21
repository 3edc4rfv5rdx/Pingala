#include "screenkeeper.h"

#include "statetracker.h"

#include <QApplication>
#include <QCursor>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QWidget>

namespace pingala {

namespace {

const int CHECK_INTERVAL_MS = 1000;
const qint64 MS_PER_MINUTE = 60 * MS_PER_SECOND;

} // namespace

ScreenKeeper::ScreenKeeper(const ScreenSchedule &schedule, QObject *parent)
    : QObject(parent)
    , m_schedule(schedule)
    , m_workTime(pingala::isWorkTime(schedule, QDateTime::currentDateTime()))
    , m_mouseAt(QCursor::pos())
{
    m_idle.start();
    connect(&m_timer, &QTimer::timeout, this,
            [this] { check(QDateTime::currentDateTime(), m_idle.elapsed()); });
    m_timer.start(CHECK_INTERVAL_MS);
    qApp->installEventFilter(this);
}

void ScreenKeeper::setSchedule(const ScreenSchedule &schedule)
{
    m_schedule = schedule;
    const QDateTime now = QDateTime::currentDateTime();
    // Work that begins because the settings say so is no morning.
    if (pingala::isWorkTime(m_schedule, now))
        m_workTime = true;
    if (isMapTime(m_schedule, now))
        turn(false);
}

void ScreenKeeper::check(const QDateTime &now, qint64 idleMs)
{
    const bool workTime = pingala::isWorkTime(m_schedule, now);
    const bool timeIsNew = workTime != m_workTime;
    m_workTime = workTime;
    // Once on, it stays until the user does something or work begins.
    if (isMapTime(m_schedule, now)) {
        if ((timeIsNew && workTime) || !m_startedByUser)
            turn(false);
    } else if (idleMs >= m_schedule.idleMinutes * MS_PER_MINUTE) {
        turn(true);
    }
    if (timeIsNew && workTime)
        emit workBegan();
    else if (timeIsNew)
        emit workEnded();
}

void ScreenKeeper::startScreensaver()
{
    turn(true);
    m_startedByUser = m_on;
}

void ScreenKeeper::turn(bool on)
{
    if (on == m_on)
        return;
    m_on = on;
    m_startedByUser = false;
    if (on) {
        m_mouseAt = QCursor::pos();
        while (QWidget *popup = QApplication::activePopupWidget())
            popup->close(); // a menu left open would stay over it
    } else {
        m_idle.restart();
    }
    emit screensaverChanged(on);
}

bool ScreenKeeper::isRestOfWaking(QEvent *event)
{
    if (!m_waking)
        return false;
    switch (event->type()) {
    case QEvent::ShortcutOverride:
    case QEvent::KeyPress:
        if (static_cast<QKeyEvent *>(event)->isAutoRepeat())
            return true;
        m_waking = false;
        return false;
    case QEvent::KeyRelease:
        m_waking = static_cast<QKeyEvent *>(event)->isAutoRepeat();
        return true;
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonDblClick:
        m_waking = false;
        return false;
    case QEvent::MouseMove:
        return static_cast<QMouseEvent *>(event)->buttons() != Qt::NoButton;
    case QEvent::MouseButtonRelease:
        m_waking = static_cast<QMouseEvent *>(event)->buttons() != Qt::NoButton;
        return true;
    default:
        return false;
    }
}

bool ScreenKeeper::eventFilter(QObject *watched, QEvent *event)
{
    if (isRestOfWaking(event)) {
        event->accept();
        return true;
    }

    switch (event->type()) {
    case QEvent::ShortcutOverride:
        if (m_on) {
            // Accepted, it comes again as a press of the key, not a shortcut.
            event->accept();
            return true;
        }
        m_idle.restart();
        break;
    case QEvent::KeyPress:
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonDblClick:
    case QEvent::Wheel:
    case QEvent::TouchBegin:
        if (m_on) {
            m_waking = event->type() != QEvent::Wheel && event->type() != QEvent::TouchBegin;
            turn(false);
            event->accept();
            return true;
        }
        m_idle.restart();
        break;
    case QEvent::MouseMove: {
        // It also comes with the mouse at rest, when windows change.
        const QPoint at = static_cast<QMouseEvent *>(event)->globalPosition().toPoint();
        const int way = (at - m_mouseAt).manhattanLength();
        if (m_on) {
            // A table that shakes is not the user.
            if (way < QApplication::startDragDistance())
                return true;
            m_mouseAt = at;
            turn(false);
            return true;
        }
        if (way > 0) {
            m_mouseAt = at;
            m_idle.restart();
        }
        break;
    }
    default:
        break;
    }
    return QObject::eventFilter(watched, event);
}

} // namespace pingala
