#pragma once

#include "alarmsound.h"
#include "alarmtracker.h"

#include <QColor>
#include <QObject>
#include <QTimer>
#include <QVariantAnimation>

namespace pingala {

// Gives the alarms: when the background flashes and how, what blinks, and
// when all of it is repeated.
class Alarms : public QObject
{
    Q_OBJECT

public:
    explicit Alarms(QObject *parent = nullptr);

    const AlarmConfig &config() const { return m_config; }
    void setConfig(const AlarmConfig &config);

    // Another map is shown.
    void reset();
    // See AlarmTracker::update(); to be called whenever something may have
    // changed.
    void update(const NetworkMap &map, const QHash<int, NodeState> &states, bool online);
    void acknowledge();
    // See AlarmTracker::remind(); gives the alarm at once.
    void remind();
    void startRecord() { m_tracker.startRecord(); }

    const AlarmTracker &tracker() const { return m_tracker; }
    bool isPending() const { return m_tracker.pending() != AlarmEvent::None; }
    QSet<int> unacknowledged() const { return m_tracker.unacknowledged(); }
    AlarmSound &sound() { return m_sound; }
    // Of the frame around the map; invalid for none.
    QColor frameColor() const;

signals:
    // isPending(), unacknowledged() or frameColor() may have changed.
    void pendingChanged();
    // What to lay over the background; transparent for nothing.
    void backgroundChanged(const QColor &color);
    // The squares of the unacknowledged nodes are to be dim now, or bright.
    void blinked(bool dim);

private:
    // Flashes and sounds.
    void give(AlarmEvent event);
    void flash(const QColor &color, int count);
    void stopFlash();
    // Starts or stops what goes on while an alarm is pending.
    void followPending();

    AlarmConfig m_config;
    AlarmTracker m_tracker;
    AlarmSound m_sound;
    QVariantAnimation m_flash;
    QColor m_flashColor;
    QTimer m_repeatTimer;
    QTimer m_blinkTimer;
    bool m_dim = false;
};

} // namespace pingala
