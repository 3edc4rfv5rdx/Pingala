#include "alarmsound.h"

#include "appsettings.h"
#include "jsonio.h"

#include <QAudio>
#include <QAudioDevice>
#include <QDir>
#include <QStringList>
#include <QUrl>

#include <algorithm>

namespace pingala {

namespace {

const char FALL_SOUND[] = "qrc:/sounds/fall.wav";
const char RISE_SOUND[] = "qrc:/sounds/rise.wav";

} // namespace

AlarmSound::AlarmSound(QObject *parent)
    : QObject(parent)
{
    // An output that comes or goes, a USB card plugged in, is taken at once.
    connect(&m_devices, &QMediaDevices::audioOutputsChanged, this, [this] {
        chooseDevice();
        showError();
    });
    for (QSoundEffect *effect : {&m_fall, &m_rise})
        connect(effect, &QSoundEffect::statusChanged, this, &AlarmSound::showError);
}

QList<SoundOutput> AlarmSound::outputs(const QString &chosen)
{
    QList<SoundOutput> list{{tr("System output"), QString()}};
    bool found = chosen.isEmpty();
    const QList<QAudioDevice> devices = QMediaDevices::audioOutputs();
    for (const QAudioDevice &device : devices) {
        const QString id = QString::fromUtf8(device.id());
        list.append({device.description(), id});
        found = found || id == chosen;
    }
    // One unplugged now stays chosen.
    if (!found)
        list.append({chosen, chosen});
    return list;
}

void AlarmSound::setConfig(const AlarmConfig &config)
{
    m_config = config;
    if (!m_config.sound)
        stop();
    chooseDevice();
    load(m_fall, m_config.fallSound, QLatin1String(FALL_SOUND));
    load(m_rise, m_config.riseSound, QLatin1String(RISE_SOUND));
    // The ear does not hear an amplitude in a straight line.
    const qreal volume = QAudio::convertVolume(m_config.volumePercent / 100.0,
                                               QAudio::LogarithmicVolumeScale,
                                               QAudio::LinearVolumeScale);
    for (QSoundEffect *effect : {&m_fall, &m_rise})
        effect->setVolume(float(volume));
    showError();
}

void AlarmSound::setSilent(bool silent)
{
    m_silent = silent;
    if (m_silent)
        stop();
}

void AlarmSound::play(AlarmEvent event)
{
    if (!m_config.sound || m_silent || event == AlarmEvent::None)
        return;
    stop(); // one alarm at a time
    (event == AlarmEvent::Rise ? m_rise : m_fall).play();
}

void AlarmSound::stop()
{
    m_fall.stop();
    m_rise.stop();
}

void AlarmSound::chooseDevice()
{
    QAudioDevice device = QMediaDevices::defaultAudioOutput();
    m_deviceMissing = false;
    if (!m_config.soundDevice.isEmpty()) {
        const QList<QAudioDevice> outputs = QMediaDevices::audioOutputs();
        const QByteArray id = m_config.soundDevice.toUtf8();
        const auto found = std::find_if(outputs.cbegin(), outputs.cend(),
                                        [&id](const QAudioDevice &output) { return output.id() == id; });
        if (found != outputs.cend())
            device = *found;
        else
            m_deviceMissing = true;
    }
    for (QSoundEffect *effect : {&m_fall, &m_rise}) {
        if (effect->audioDevice() != device)
            effect->setAudioDevice(device);
    }
}

void AlarmSound::load(QSoundEffect &effect, const QString &path, const QString &builtIn)
{
    // A name alone is looked for beside the settings.
    const QUrl source = path.isEmpty()
                            ? QUrl(builtIn)
                            : QUrl::fromLocalFile(QDir(AppSettings::dataFolder()).filePath(path));
    if (effect.source() != source)
        effect.setSource(source);
}

void AlarmSound::showError()
{
    QStringList lines;
    if (m_config.sound) {
        if (m_deviceMissing)
            lines.append(withPlace(m_config.soundDevice, tr("no such sound output")));
        for (const QSoundEffect *effect : {&m_fall, &m_rise}) {
            if (effect->status() == QSoundEffect::Error)
                lines.append(withPlace(effect->source().toDisplayString(QUrl::PreferLocalFile),
                                       tr("cannot be played")));
        }
    }
    const QString error = lines.join(QLatin1Char('\n'));
    if (error == m_error)
        return;
    m_error = error;
    emit errorChanged();
}

} // namespace pingala
