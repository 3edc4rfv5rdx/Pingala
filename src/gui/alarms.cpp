#include "alarms.h"

#include "statetracker.h"
#include "theme.h"

#include <cmath>

namespace pingala {

namespace {

const int FLASH_MS = 1000;
const int ALARM_FLASHES = 5;
const int RISE_FLASHES = 2;
const int WARNING_FLASHES = 3;
const int BLINK_MS = 500;
const double PI = 3.14159265358979;

} // namespace

Alarms::Alarms(QObject *parent)
    : QObject(parent)
{
    // The value counts the flashes; each begins and ends with nothing.
    m_flash.setStartValue(0.0);
    connect(&m_flash, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
        QColor color = m_flashColor;
        color.setAlphaF(float((1 - std::cos(2 * PI * value.toDouble())) / 2));
        emit backgroundChanged(color);
    });
    connect(&m_flash, &QVariantAnimation::finished, this, &Alarms::stopFlash);
    connect(&m_repeatTimer, &QTimer::timeout, this, [this] { give(m_tracker.pending()); });
    m_blinkTimer.setInterval(BLINK_MS);
    connect(&m_blinkTimer, &QTimer::timeout, this, [this] {
        m_dim = !m_dim;
        emit blinked(m_dim);
    });
}

void Alarms::setConfig(const AlarmConfig &config)
{
    m_config = config;
    m_sound.setConfig(config);
    if (!m_config.flash)
        stopFlash();
    m_repeatTimer.stop();
    followPending();
}

void Alarms::reset()
{
    m_tracker.reset();
    stopFlash();
    m_sound.stop();
    followPending();
}

void Alarms::update(const NetworkMap &map, const QHash<int, NodeState> &states, bool online)
{
    const AlarmEvent pendingBefore = m_tracker.pending();
    const AlarmEvent event = m_tracker.update(map, states, online);
    if (event == AlarmEvent::Fall || event == AlarmEvent::NoNetwork)
        m_repeatTimer.stop(); // counts anew from this one
    followPending();
    if (event != AlarmEvent::None) {
        give(event);
    } else if (pendingBefore != AlarmEvent::None && !isPending()) {
        stopFlash();
        m_sound.stop();
    }
    // The flash of an alarm is not cut short for it.
    const bool alarmFlashing = m_flash.state() == QAbstractAnimation::Running
                               && (m_flashColor == color::FALL_FLASH
                                   || m_flashColor == color::NO_NETWORK_FLASH);
    if (m_tracker.hasNewWarning()) {
        if (!alarmFlashing)
            flash(color::WARNING_FLASH, WARNING_FLASHES);
        m_sound.playWarning();
    }
}

void Alarms::acknowledge()
{
    m_tracker.acknowledge();
    stopFlash();
    m_sound.stop();
    followPending();
}

void Alarms::remind()
{
    m_tracker.remind();
    m_repeatTimer.stop(); // counts anew from now
    followPending();
    give(m_tracker.pending());
}

QColor Alarms::frameColor() const
{
    if (!m_config.flash)
        return QColor();
    switch (m_tracker.pending()) {
    case AlarmEvent::Fall:
        return color::FALL_FRAME;
    case AlarmEvent::NoNetwork:
        return color::NO_NETWORK_FRAME;
    case AlarmEvent::Rise:
    case AlarmEvent::None:
        break;
    }
    return QColor();
}

void Alarms::give(AlarmEvent event)
{
    if (event == AlarmEvent::Fall)
        flash(color::FALL_FLASH, ALARM_FLASHES);
    else if (event == AlarmEvent::NoNetwork)
        flash(color::NO_NETWORK_FLASH, ALARM_FLASHES);
    else if (event == AlarmEvent::Rise)
        flash(color::RISE_FLASH, RISE_FLASHES);
    m_sound.play(event);
}

void Alarms::flash(const QColor &color, int count)
{
    if (!m_config.flash)
        return;
    m_flash.stop();
    m_flashColor = color;
    m_flash.setEndValue(double(count));
    m_flash.setDuration(count * FLASH_MS);
    m_flash.start();
}

void Alarms::stopFlash()
{
    m_flash.stop();
    emit backgroundChanged(Qt::transparent);
}

void Alarms::followPending()
{
    if (!isPending())
        m_repeatTimer.stop();
    else if (!m_repeatTimer.isActive())
        m_repeatTimer.start(m_config.repeatSeconds * MS_PER_SECOND);

    if (unacknowledged().isEmpty()) {
        m_blinkTimer.stop();
        m_dim = false;
        emit blinked(false);
    } else if (!m_blinkTimer.isActive()) {
        m_blinkTimer.start();
    }
    emit pendingChanged();
}

} // namespace pingala
