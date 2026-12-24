#pragma once

#include "alarmtracker.h"

#include <QAudioDevice>
#include <QMediaDevices>
#include <QObject>
#include <QSoundEffect>

#include <memory>

namespace pingala {

// An output alarms can be heard from.
struct SoundOutput
{
    QString name;
    // Empty for the system's own.
    QString id;
};

// Plays the alarms through the output chosen in the settings. When that
// output is absent they go to the system's one, and it is told.
class AlarmSound : public QObject
{
    Q_OBJECT

public:
    explicit AlarmSound(QObject *parent = nullptr);

    // Those to choose from: the system's own, every one there now, and the
    // one of this id when it is not there.
    static QList<SoundOutput> outputs(const QString &chosen);

    void setConfig(const AlarmConfig &config);
    // Nothing is heard while it is; what plays stops.
    void setSilent(bool silent);
    void play(AlarmEvent event);
    // Three short beeps; the sound of a fall is not cut short for them.
    void playWarning();
    void stop();

    // Why the alarms may not be heard as chosen; empty when nothing is wrong.
    QString error() const { return m_error; }

signals:
    void errorChanged();

private:
    // The output chosen, or the system's one.
    QAudioDevice chooseDevice();
    // Makes the sounds ready for that output, as the settings say.
    void prepare();
    void prepare(std::unique_ptr<QSoundEffect> &effect, const QAudioDevice &device,
                 const QString &path, const QString &builtIn);
    void showError();

    AlarmConfig m_config;
    bool m_silent = false;
    bool m_deviceMissing = false;
    QString m_error;
    QMediaDevices m_devices;
    // Never null.
    std::unique_ptr<QSoundEffect> m_fall;
    std::unique_ptr<QSoundEffect> m_rise;
    std::unique_ptr<QSoundEffect> m_warning;
};

} // namespace pingala
