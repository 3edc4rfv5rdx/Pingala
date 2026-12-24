#include "alarmsound.h"

#include "appsettings.h"
#include "jsonio.h"

#include <QAudio>
#include <QDir>
#include <QStringList>
#include <QUrl>

#include <algorithm>
#include <utility>

namespace pingala {

namespace {

const char FALL_SOUND[] = "qrc:/sounds/fall.wav";
const char RISE_SOUND[] = "qrc:/sounds/rise.wav";
const char WARNING_SOUND[] = "qrc:/sounds/warning.wav";

} // namespace

AlarmSound::AlarmSound(QObject *parent)
    : QObject(parent)
    , m_fall(std::make_unique<QSoundEffect>())
    , m_rise(std::make_unique<QSoundEffect>())
    , m_warning(std::make_unique<QSoundEffect>())
{
    // An output that comes or goes, a USB card plugged in, is taken at once.
    connect(&m_devices, &QMediaDevices::audioOutputsChanged, this, [this] {
        prepare();
        showError();
    });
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
    prepare();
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
    if (!(event == AlarmEvent::Rise ? m_config.riseOn : m_config.fallOn))
        return;
    stop(); // one alarm at a time
    (event == AlarmEvent::Rise ? m_rise : m_fall)->play();
}

void AlarmSound::playWarning()
{
    if (!m_config.sound || !m_config.warningOn || m_silent || m_fall->isPlaying())
        return;
    stop();
    m_warning->play();
}

void AlarmSound::stop()
{
    m_fall->stop();
    m_rise->stop();
    m_warning->stop();
}

QAudioDevice AlarmSound::chooseDevice()
{
    m_deviceMissing = false;
    if (!m_config.soundDevice.isEmpty()) {
        const QList<QAudioDevice> outputs = QMediaDevices::audioOutputs();
        const QByteArray id = m_config.soundDevice.toUtf8();
        const auto found = std::find_if(outputs.cbegin(), outputs.cend(),
                                        [&id](const QAudioDevice &output) { return output.id() == id; });
        if (found != outputs.cend())
            return *found;
        m_deviceMissing = true;
    }
    return QMediaDevices::defaultAudioOutput();
}

void AlarmSound::prepare()
{
    const QAudioDevice device = chooseDevice();
    prepare(m_fall, device, m_config.fallSound, QLatin1String(FALL_SOUND));
    prepare(m_rise, device, m_config.riseSound, QLatin1String(RISE_SOUND));
    prepare(m_warning, device, m_config.warningSound, QLatin1String(WARNING_SOUND));
}

void AlarmSound::prepare(std::unique_ptr<QSoundEffect> &effect, const QAudioDevice &device,
                         const QString &path, const QString &builtIn)
{
    // Qt 6.4 keeps a sound on the output it was loaded for: another output
    // takes another sound.
    if (effect->audioDevice() != device)
        effect = std::make_unique<QSoundEffect>(device);
    connect(effect.get(), &QSoundEffect::statusChanged, this, &AlarmSound::showError,
            Qt::UniqueConnection);
    // The ear does not hear an amplitude in a straight line.
    effect->setVolume(float(QAudio::convertVolume(m_config.volumePercent / 100.0,
                                                  QAudio::LogarithmicVolumeScale,
                                                  QAudio::LinearVolumeScale)));
    // A name alone is looked for beside the settings.
    const QUrl source = path.isEmpty()
                            ? QUrl(builtIn)
                            : QUrl::fromLocalFile(QDir(AppSettings::dataFolder()).filePath(path));
    if (effect->source() != source)
        effect->setSource(source);
}

void AlarmSound::showError()
{
    QStringList lines;
    if (m_config.sound) {
        if (m_deviceMissing)
            lines.append(withPlace(m_config.soundDevice, tr("no such sound output")));
        const std::pair<const QSoundEffect *, bool> sounds[] = {
            {m_fall.get(), m_config.fallOn},
            {m_rise.get(), m_config.riseOn},
            {m_warning.get(), m_config.warningOn}};
        for (const auto &[effect, on] : sounds) {
            if (on && effect->status() == QSoundEffect::Error)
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
